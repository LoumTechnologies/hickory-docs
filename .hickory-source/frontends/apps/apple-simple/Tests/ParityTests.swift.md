<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Execute the shared pane scenarios in Swift

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The answer replacement witness keeps buffer identity, selection and the unsent
response while host-owned text advances. The mounted AppKit witness checks that
the recorded cards refuse text input and that an advancing answer retains its
native selection and viewport. The composer uses a separate editor and Undo
history. The witness inserts a newline with Shift+Return, sends the resulting
draft with Return and verifies Return leaves marked text with AppKit.

The language-cache witnesses retain colors on unchanged Unicode text, exercise a real AppKit edit/undo and the refresh task with a closed channel, and reject stale completion writes. A second paint of the same source with no semantic tokens must keep its local syntax colors. The opt-in live-provider witness opens a literate buffer after a plain Python buffer already received tokens on the same connection, then checks mapped colors and completion. Mobile gestures still need device acceptance.

The large-document witness crosses the former formatting cutoff using emoji,
then tests the inclusive UTF-16 boundary and changes the limit on a retained
AppKit editor. The original source and selection survive both repaint directions.

The gutter witness lays out real AppKit text, including wrapped text and empty final fragments, and checks the logical rows used to draw numbers. It does not verify UIKit or Compose rendering.

The resize arithmetic witness applies repeated samples relative to the same
start value, exercises both signs of movement and reverses after clamping.
This checks the sizing policy, not the platform's delivery of pointer events
or visual smoothness during a real drag.

These cases consume the same JSON as the browser tests. They check user-visible tab membership and active-tab validity independently of view framework and internal split identifiers.

The table replacement witnesses admit only prose cells, retain CRLF and Unicode source ranges, and inspect AppKit’s actual grid frame and following text geometry. The scanner callback must also refresh the measured line rail without a scroll event. Source reveal and native undo keep the same text storage. The anchor witness drives native backward/forward Delete at the table’s boundaries and in its cells, then checks that source mode and ordinary prose deletion still work. These are in-process geometry checks; they do not establish device gestures or screen-reader acceptance.

The Mac wheel witness moves a mounted WebKit grid under a fixed point in the
document viewport. It checks that only a primary click gives the grid wheel
input, that pointer exit applies to the next gesture, and that the preceding
trackpad gesture keeps its recipient through momentum. The mounted spreadsheet
witness also checks WebKit's scroll containment style.

The equation-range witness separates full presentation syntax from the editable
body, including Unicode and CRLF. The live document witness uses real KaTeX inside
an AppKit text view: it checks same-row placement and following punctuation for
two inline formulas, compact block height without retained source rows, narrower
window bounds, readable pending source, caret-triggered source reveal, contextual
edit/undo and retiring a preview after a source revision. This is native geometry
and source-safety evidence, not a framework-independent system test or a visual
acceptance receipt from a physical device.

The resource witnesses model the installed Mac app as well as the package build directory. The opt-in WebKit sizing witness renders a wide graph into two viewport sizes and checks its bounds and aspect ratio, then renders a nested fraction in the smaller slot. It checks actual bundled engines, but does not establish mobile visual acceptance.

The indentation witness checks four spaces, two spaces, literal tabs, whitespace-only fallback and two successive Tab presses after partial indentation. These assertions protect alignment without needing a language server.

The mounted spreadsheet witness loads the app's packaged grid in a read-only
preview, attaches workspace permissions and verifies that languages appear.
It presses Enter above the table and checks that its source range moves
immediately. After parsing, the same WebView still owns the grid.
A formula typed into that same WebView must reach the host as Python and
display its result while the Markdown bytes still carry the expression.
The test double supplies the HTTP response. The browser spreadsheet witness
runs the same range sum through the real evaluator.

The pending-parse witness also inserts a blank line between a heading and its
table. It checks the grid's exact source slice before the scanner can correct
its range, since the right row count alone can hide a stray leading newline.

The Agent reading witness checks the request shared by Send and edit refresh. The
host still receives exact buffer text with an explicit empty model reading scope.

The package wire fixture gives a dependency three candidate identities.
Only the row with both the parent's target and the edge's source is a match.
The restore fixture checks that an inspected guard can be sent only for its
own workspace and a restorable saved manifest. The edit fixture also checks
that the returned preimage still hashes to the inspected manifest.

The solution report witness exercises the Apple source-jump gate with a
completed report, changed bytes, absent evidence and invalid UTF-16 columns.

Separate media from link navigation in the native parser so inline code stays
readable as source and never causes a media load.

<ui:copy id="simple-7d7b2a4b09-0">
// Contract: .hickory-source/frontends/contract.md
import XCTest
#if os(macOS)
import AppKit
import SwiftUI
import WebKit
#endif
@testable import HickorySimple

final class ParityTests: XCTestCase {
    func testSolutionBuildDiagnosticRequiresSavedBytesAndValidPosition() throws {
        let source = "😀x\r\nsecond\n"
        let hash = nativeSourceHash(source)
        func row(line: Int = 1, column: Int, includeProof: Bool = true) -> NativeBuildDiagnostic {
            NativeBuildDiagnostic(path: "File.cs", line: line, column: column,
                                  severity: "error", code: "CS1001", message: "Expected identifier", source_hash: includeProof ? hash : nil)
        }
        XCTAssertTrue(row(column: 3).matches(source))
        XCTAssertTrue(row(column: 4).matches(source))
        XCTAssertTrue(row(line: 2, column: 1).matches(source))
        XCTAssertFalse(row(column: 3).matches(source + " "))
        XCTAssertFalse(row(column: 3, includeProof: false).matches(source))
        XCTAssertFalse(row(column: 2).matches(source))
        XCTAssertFalse(row(column: 5).matches(source))
        XCTAssertFalse(row(line: 4, column: 1).matches(source))
        let reports = [row(column: 3), row(column: 4), row(column: 2), row(line: 2, column: 1, includeProof: false)]
        XCTAssertEqual(NativeBuildDiagnostic.gutterLines(path: "File.cs", source: source, reports: reports), [0])
        XCTAssertTrue(NativeBuildDiagnostic.gutterLines(path: "Other.cs", source: source, reports: reports).isEmpty)
        XCTAssertTrue(NativeBuildDiagnostic.gutterLines(path: "File.cs", source: source + " ", reports: reports).isEmpty)
        var mapped = row(line: 2, column: 1)
        mapped.generated_location = NativeBuildOutput(path: "Generated.cs", line: 1, column: 2,
                                                       source_hash: nativeSourceHash("code"))
        XCTAssertEqual(NativeBuildDiagnostic.gutterLines(path: "Generated.cs", source: "code", reports: [mapped]), [0])
        XCTAssertTrue(NativeBuildDiagnostic.gutterLines(path: "Generated.cs", source: "changed", reports: [mapped]).isEmpty)
        XCTAssertEqual(NativeBuildDiagnostic.gutterLines(path: "File.cs", source: source, reports: [mapped]), [1])
    }

    func testSolutionBuildRequestKeepsTheInspectedConfigurationAndWorkspace() throws {
        let hash = String(repeating: "a", count: 64)
        let wire = Data("""
        {"workspace_id":"current","manifest_hash":"\(hash)","can_build":true,
         "members":["App/App.csproj"],"configurations":[{"configuration":"Release","platform":"Any CPU"}]}
        """.utf8)
        let reading = try JSONDecoder().decode(NativeProjectMembership.self, from: wire)
        let selection = try XCTUnwrap(reading.configurations?.first)
        XCTAssertEqual(reading.members, ["App/App.csproj"])
        let body = try reading.buildRequest(manifest: "My App.slnx", workspace: "current", selection: selection)
        XCTAssertEqual(body["manifest"] as? String, "My App.slnx")
        XCTAssertEqual(body["manifest_hash"] as? String, hash)
        XCTAssertEqual(body["configuration"] as? [String: String], ["configuration": "Release", "platform": "Any CPU"])
        XCTAssertNil(try reading.buildRequest(manifest: "My App.slnx", workspace: "current", selection: nil)["configuration"])
        XCTAssertThrowsError(try reading.buildRequest(manifest: "My App.slnx", workspace: "old", selection: selection))
        XCTAssertThrowsError(try reading.buildRequest(manifest: "My App.slnx", workspace: "current",
                                                       selection: .init(configuration: "Unknown", platform: "Any CPU")))
    }

    func testStandaloneBuildRequestKeepsTheInspectedFramework() throws {
        let hash = String(repeating: "a", count: 64)
        let wire = Data("""
        {"workspace_id":"current","manifest_hash":"\(hash)","can_build":true,"can_rebuild":true,"can_clean":true,"can_publish":true,"can_pack":true,"can_test":true,"can_analyze":true,"analyze_configurations":[{"configuration":"lint","platform":"Workflow"}],"last_test":{"terminal":"prior-test","title":"Test","exit_code":9},"test_configurations":[{"configuration":"verify","platform":"Workflow"}],"pack_configurations":[{"configuration":"archive","platform":"Workflow"}],"members":["App.csproj"],
         "configurations":[{"configuration":"Release","platform":"AnyCPU","framework":"net10.0"}]}
        """.utf8)
        let reading = try JSONDecoder().decode(NativeProjectMembership.self, from: wire)
        let selection = try XCTUnwrap(reading.configurations?.first)
        XCTAssertEqual(selection.label, "Release · AnyCPU · net10.0")
        let body = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: selection, operation: .rebuild)
        XCTAssertEqual(body["operation"] as? String, "rebuild")
        let clean = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: selection, operation: .clean)
        XCTAssertEqual(clean["operation"] as? String, "clean")
        let publish = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: selection, operation: .publish)
        XCTAssertEqual(publish["operation"] as? String, "publish")
        let archive = try XCTUnwrap(reading.pack_configurations?.first)
        let pack = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: archive, operation: .pack)
        XCTAssertEqual((pack["configuration"] as? [String: String])?["configuration"], "archive")
        XCTAssertThrowsError(try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: selection, operation: .pack))
        XCTAssertEqual(reading.last_test?.terminal, "prior-test")
        XCTAssertEqual(reading.last_test?.label, "Last test terminal · exit 9")
        let verify = try XCTUnwrap(reading.test_configurations?.first)
        let test = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: verify, operation: .test)
        XCTAssertEqual(test["operation"] as? String, "test")
        let rerun = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: nil, operation: .test, repeatTest: reading.last_test?.terminal)
        XCTAssertEqual(rerun["repeat_test"] as? String, "prior-test")
        XCTAssertNil(rerun["configuration"])
        let lint = try XCTUnwrap(reading.analyze_configurations?.first)
        let analyze = try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: lint, operation: .analyze)
        XCTAssertEqual(analyze["operation"] as? String, "analyze")
        XCTAssertEqual((analyze["configuration"] as? [String: String])?["configuration"], "lint")
        XCTAssertThrowsError(try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: selection, operation: .analyze))
        XCTAssertEqual((test["configuration"] as? [String: String])?["configuration"], "verify")
        XCTAssertThrowsError(try reading.buildRequest(manifest: "App.csproj", workspace: "current", selection: archive, operation: .test))
        XCTAssertEqual((publish["configuration"] as? [String: String])?["framework"], "net10.0")
        XCTAssertEqual((clean["configuration"] as? [String: String])?["framework"], "net10.0")
        XCTAssertEqual(body["configuration"] as? [String: String],
                       ["configuration": "Release", "platform": "AnyCPU", "framework": "net10.0"])
        XCTAssertThrowsError(try reading.buildRequest(manifest: "App.csproj", workspace: "current",
                                                       selection: .init(configuration: "Release", platform: "AnyCPU", framework: "net8.0")))
    }

    func testSavedPackageRestoreUsesTheInspectedManifestGuard() throws {
        let workspace = "workspace"
        let manifest = "nested/My App.csproj"
        let hash = String(repeating: "a", count: 64)
        func decode(hash: String, canRestore: Bool, canCheckUpdates: Bool = false) throws -> NativePackageReading {
            let data = try JSONSerialization.data(withJSONObject: [
                "workspace_id": workspace, "manifest_hash": hash, "can_restore": canRestore, "can_check_updates": canCheckUpdates, "packages": [String]()
            ])
            return try JSONDecoder().decode(NativePackageReading.self, from: data)
        }
        let reading = try decode(hash: hash, canRestore: true)
        XCTAssertEqual(try reading.restoreRequest(manifest: manifest, workspace: workspace),
                       ["manifest": manifest, "workspace_id": workspace, "manifest_hash": hash])
        XCTAssertThrowsError(try reading.restoreRequest(manifest: manifest, workspace: "other"))
        XCTAssertThrowsError(try decode(hash: hash, canRestore: false).restoreRequest(manifest: manifest, workspace: workspace))
        XCTAssertThrowsError(try decode(hash: "invalid", canRestore: true).restoreRequest(manifest: manifest, workspace: workspace))
        XCTAssertThrowsError(try reading.restoreRequest(manifest: manifest, workspace: workspace, action: .checkUpdates))
        let canCheck = try decode(hash: hash, canRestore: false, canCheckUpdates: true)
        XCTAssertEqual(try canCheck.restoreRequest(manifest: manifest, workspace: workspace, action: .checkUpdates),
                       ["manifest": manifest, "workspace_id": workspace, "manifest_hash": hash])
    }

    func testSavedPackageEditValidatesItsPreimageAndWorkspace() throws {
        let before = "<Project />"
        let hash = nativeSourceHash(before)
        let body: [String: Any] = ["workspace_id": "workspace", "manifest_hash": hash, "can_edit": true, "packages": [String]()]
        let reading = try JSONDecoder().decode(NativePackageReading.self, from: JSONSerialization.data(withJSONObject: body))
        let request = try reading.editRequest(manifest: "App.csproj", workspace: "workspace", name: "Example", version: "2")
        XCTAssertEqual(request["manifest_hash"] as? String, hash)
        XCTAssertEqual(request["change"] as? [String: String], ["kind": "set", "name": "Example", "version": "2"])
        XCTAssertThrowsError(try reading.editRequest(manifest: "App.csproj", workspace: "old", name: "Example", version: nil))
        let edit = NativePackageEdit(workspace_id: "workspace", before: before, after: "<Project></Project>")
        XCTAssertNoThrow(try edit.validate(workspace: "workspace", hash: hash))
        XCTAssertThrowsError(try edit.validate(workspace: "old", hash: hash))
        XCTAssertThrowsError(try edit.validate(workspace: "workspace", hash: nativeSourceHash("altered")))
    }

    func testSavedPackageEdgesKeepTargetAndSourceIdentity() throws {
        let wire = Data("""
        {"workspace_id":"workspace","packages":[{"name":"Root","requirement":"1","conditions":[]}],
         "restore":{"state":"available","source":"obj/project.assets.json","packages":[
          {"name":"Root","version":"1","target":"net8.0","dependencies":[{"name":"Shared","version":"2","source":"registry-one"}]},
          {"name":"Shared","version":"2","target":"net8.0","source":"registry-one"},
          {"name":"Shared","version":"2","target":"net9.0","source":"registry-one"},
          {"name":"Shared","version":"2","target":"net8.0","source":"registry-two"}]}}
        """.utf8)
        let reading = try JSONDecoder().decode(NativePackageReading.self, from: wire)
        let packages = try XCTUnwrap(reading.restore?.packages)
        let parent = try XCTUnwrap(packages.first)
        let edge = try XCTUnwrap(parent.dependencies?.first)
        XCTAssertEqual(reading.packages.first?.requirement, "1")
        XCTAssertEqual(packages.filter { $0.id == edge.identity(target: parent.target) }.map(\.id), [packages[1].id])
    }

    #if os(macOS)
    @MainActor func testMacWheelKeepsDocumentUntilTableClickAndRetainsGestureMomentum() throws {
        let file = FileNode(name: "tracker.md", path: "tracker.md", dir: false)
        let source = "| Task | Status |\n| --- | --- |\n| Review | Open |\n"
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let table = try XCTUnwrap(inlineTables(computeInlineMarkup(source, path: file.path)).first)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 500, height: 320),
                              styleMask: [.titled], backing: .buffered, defer: false)
        let scroll = NSScrollView(frame: NSRect(x: 24, y: 10, width: 430, height: 300))
        let document = NSView(frame: NSRect(x: 0, y: 0, width: 420, height: 900))
        scroll.documentView = document
        window.contentView?.addSubview(scroll)
        let coordinator = NativeTableCoordinator(table: table, source: source, buffer: buffer, onReady: {})
        let web = makeNativeTableView(coordinator)
        web.frame = NSRect(x: 20, y: 90, width: 320, height: 180)
        document.addSubview(web)
        scroll.contentView.scroll(to: NSPoint(x: 0, y: 300))
        let router = MacDocumentWheelRouter(scroll: scroll, buffer: buffer)
        let point = scroll.convert(NSPoint(x: 140, y: 150), to: nil)
        let outside = scroll.convert(NSPoint(x: 385, y: 150), to: nil)

        func check(_ expected: NSView, at location: NSPoint = point,
                   phase: NSEvent.Phase = [], momentum: NSEvent.Phase = [],
                   line: UInt = #line) {
            let destination = router.destination(for: .scrollWheel, in: window, at: location,
                                                 phase: phase, momentum: momentum)
            switch destination {
            case .scroll(let owner): XCTAssertTrue(owner === expected && owner === scroll, line: line)
            case .table(let owner): XCTAssertTrue(owner === expected && owner === web, line: line)
            default: XCTFail("Expected a routed wheel event", line: line)
            }
        }

        check(scroll)
        scroll.contentView.scroll(to: .zero)
        check(scroll) // The grid has moved under the stationary pointer.
        _ = router.destination(for: .mouseMoved, in: window, at: point)
        check(scroll) // Hover alone still scrolls the document.
        // Use an AppKit event so this also exercises the monitor's event-property reads.
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown, location: point, modifierFlags: [],
                                                     timestamp: 0, windowNumber: window.windowNumber,
                                                     context: nil, eventNumber: 1, clickCount: 1, pressure: 1))
        XCTAssertTrue(router.handle(click) === click)
        check(web)
        check(web, phase: .began)
        _ = router.destination(for: .mouseMoved, in: window, at: outside)
        check(web, at: outside, phase: .changed)
        check(web, at: outside, phase: .ended)
        check(web, at: outside, momentum: .began)
        check(web, at: outside, momentum: .ended)
        check(scroll, at: outside)
        check(scroll)

        check(scroll, phase: .began)
        _ = router.destination(for: .leftMouseDown, in: window, at: point)
        check(scroll, phase: .changed)
        check(scroll, phase: .ended)
        check(scroll, momentum: .began)
        check(web, phase: .began)
        web.removeFromSuperview()
        if case .discard = router.destination(for: .scrollWheel, in: window, at: point, phase: .changed) {
            // Retired recipients cannot move the document mid-gesture.
        } else {
            XCTFail("A detached table's gesture escaped into the document")
        }
    }
    @MainActor func testElementFormOwnsWheelInsideItsWindow() {
        // Contract: .hickory-source/frontends/contract.md
        let file = FileNode(name: "note.md", path: "note.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "# Note", hash: "base"))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        let surface = NSView(frame: NSRect(x: 240, y: 16, width: 350, height: 360))
        window.contentView?.addSubview(surface)
        buffer.elementFormSurface = surface
        let inside = surface.convert(NSPoint(x: 80, y: 80), to: nil)
        let outside = surface.convert(NSPoint(x: -20, y: 80), to: nil)
        XCTAssertFalse(buffer.elementFormContainsWheel(at: inside, in: window))
        buffer.elementForm = NativeElementIntent(buffer: buffer, editor: UUID(), range: NSRange(location: 0, length: 0), line: nil)
        XCTAssertTrue(buffer.elementFormContainsWheel(at: inside, in: window))
        XCTAssertFalse(buffer.elementFormContainsWheel(at: outside, in: window))
        XCTAssertFalse(buffer.elementFormContainsWheel(at: inside, in: nil))
        surface.removeFromSuperview()
        XCTAssertFalse(buffer.elementFormContainsWheel(at: inside, in: window))
    }
    #endif

    func testWorkspaceAnalysisScopeCountsUnknownAndGeneratedSources() {
        // Contract: .hickory-source/frontends/contract.md
        let a=FileNode(name:"a.py",path:"src/a.py",dir:false,language:"python")
        let scope=workspaceAnalysisScope([FileNode(name:"src",path:"src",dir:true,children:[a,FileNode(name:"out.py",path:"src/out.py",dir:false,generated_by:"owner",language:"python")]),a,FileNode(name:"notes.md",path:"notes.md",dir:false,language:"markdown"),FileNode(name:"unknown",path:"unknown",dir:false)])
        XCTAssertEqual(scope.files.map(\.path),["notes.md","src/a.py"]);XCTAssertEqual(scope.generated,1);XCTAssertEqual(scope.unclassified,1)
    }

    func testDiagnosticEngineHashesOverrideWindowCounterCoincidence() {
        // Contract: .hickory-source/frontends/contract.md
        let source="value", hash="sha256:"+nativeSourceHash(source)
        let range:[String:Any]=["start":["line":0,"character":0],"end":["line":0,"character":1]]
        var item:[String:Any]=["range":range,"message":"report","data":["hickory":["source_hash":hash],"provider":["hickory":["source_hash":"forged"]]]]
        var params:[String:Any]=["uri":"hick:///proof.py","version":99,"diagnostics":[item]]
        XCTAssertNotNil(decodeNativeDiagnostics(params,source:source,expectedVersion:1)[0].location)
        XCTAssertNil(decodeNativeDiagnostics(params,source:"changed",expectedVersion:99)[0].location)
        item["data"]=["hickory":["source_hash":NSNull()],"provider":["hickory":["source_hash":hash]]];params["diagnostics"]=[item];params["version"]=1
        let unknown=decodeNativeDiagnostics(params,source:source,expectedVersion:1)[0]
        XCTAssertEqual(unknown.message,"report");XCTAssertNil(unknown.location)
    }

    @MainActor func testWorkspaceChangeEditorBatchAdmissionAndUndo() throws {
        // Contract: .hickory-source/frontends/contract.md
        let workspace = Workspace()
        let a = DocumentBuffer(file:FileNode(name:"a.py",path:"a.py",dir:false),text:FileText(path:"a.py",content:"one",hash:"base"))
        let b = DocumentBuffer(file:FileNode(name:"b.py",path:"b.py",dir:false),text:FileText(path:"b.py",content:"one",hash:"base"))
        workspace.buffers = ["a.py":a,"b.py":b]
        let raw:[String:Any] = ["changes":["hick:///a.py":[["range":["start":["line":0,"character":0],"end":["line":0,"character":3]],"newText":"renamed"]],"hick:///b.py":[["range":["start":["line":0,"character":0],"end":["line":0,"character":3]],"newText":"renamed"]]]]
        let plan = try planWorkspaceEdit("Rename",raw:raw,sources:workspace.sourceSnapshots())
        #if os(macOS)
        let first = MacEditor(a), second = MacEditor(b)
        let windowA = NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false)
        let windowB = NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false)
        windowA.contentView = first.scroll; windowB.contentView = second.scroll
        defer { windowA.contentView = nil; windowB.contentView = nil }
        #endif
        b.saving = true; XCTAssertThrowsError(try workspace.applyWorkspacePlan(plan)); XCTAssertEqual(a.text,"one"); b.saving = false
        #if os(macOS)
        let allowed = b.canReflectWorkspaceEdits; b.canReflectWorkspaceEdits = {_,_ in false}
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(plan)); XCTAssertEqual(a.text,"one"); b.canReflectWorkspaceEdits = allowed
        #endif
        XCTAssertEqual(try workspace.applyWorkspacePlan(plan),""); XCTAssertEqual(a.text,"renamed"); XCTAssertEqual(b.text,"renamed")
        #if os(macOS)
        XCTAssertEqual(first.text.string,"renamed"); XCTAssertEqual(second.text.string,"renamed")
        first.text.undoManager?.undo(); XCTAssertEqual(a.text,"one")
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(invertChangePlan(plan))); XCTAssertEqual(b.text,"renamed")
        first.text.undoManager?.redo(); XCTAssertEqual(a.text,"renamed")
        #endif
        XCTAssertEqual(try workspace.applyWorkspacePlan(invertChangePlan(plan)),""); XCTAssertEqual(a.text,"one"); XCTAssertEqual(b.text,"one")
        XCTAssertEqual(a.base,"one"); XCTAssertEqual(b.base,"one")
    }

    func testWorkspaceChangePlanSharedSafetyCasesAndInverse() throws {
        // Contract: .hickory-source/frontends/contract.md
        let apps = URL(fileURLWithPath:#filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let fixture = try XCTUnwrap(JSONSerialization.jsonObject(with:Data(contentsOf:apps.appendingPathComponent("simple-contract/change-plan-cases.json"))) as? [String:Any])
        let rawSources = fixture["sources"] as! [String:[String:Any]]
        let sources = NativeSourceMap(rawSources.mapValues { SourceSnapshot(text:$0["text"] as! String,writable:$0["writable"] as! Bool) })
        let plan = try planWorkspaceEdit("Rename",raw:fixture["edit"]!,sources:sources)
        let expected = fixture["after"] as! [String:String]
        XCTAssertEqual(Dictionary(uniqueKeysWithValues:plan.patches.map { ($0.path,$0.after) }),expected)
        XCTAssertNil(validateChangePlan(plan,sources:sources))
        XCTAssertNoThrow(try validateReferencedTargets(plan,referencePaths:["a.py","b.py","b.py"]))
        XCTAssertThrowsError(try validateReferencedTargets(plan,referencePaths:["a.py","unopened.py"]))
        let changed = sources.mapValues { $0 }; var after = changed
        for patch in plan.patches { after[patch.path] = SourceSnapshot(text:patch.after,writable:true) }
        XCTAssertNotNil(validateChangePlan(plan,sources:after))
        let inverse = invertChangePlan(plan); XCTAssertNil(validateChangePlan(inverse,sources:after))
        for patch in inverse.patches {
            let restored = NSMutableString(string:patch.before)
            for edit in patch.edits.reversed() { restored.replaceCharacters(in:NSRange(location:edit.from,length:edit.to-edit.from),with:edit.text) }
            XCTAssertEqual(restored as String,sources[patch.path]?.text)
        }
        after["b.py"] = SourceSnapshot(text:"later edit",writable:true); XCTAssertNotNil(validateChangePlan(inverse,sources:after))
        for item in fixture["invalid"] as! [[String:Any]] {
            var captured = sources
            if let path = item["readonly"] as? String { captured[path]?.writable = false }
            XCTAssertThrowsError(try planWorkspaceEdit(item["name"] as! String,raw:item["edit"]!,sources:captured),item["name"] as! String)
            XCTAssertEqual(captured["a.py"]?.text,"é😀 one\nsecond"); XCTAssertEqual(captured["b.py"]?.text,"call(one)")
        }
    }

    @MainActor func testWorkspaceSearchUnicodeAndQueryInvalidation() {
        // Contract: .hickory-source/frontends/contract.md
        XCTAssertEqual(searchCharacter("é😀 target", byteColumn: 7), 4)
        XCTAssertNil(searchCharacter("é😀 target", byteColumn: 3)); XCTAssertNil(searchCharacter("x", byteColumn: -1)); XCTAssertNil(searchCharacter("x", byteColumn: 9))
        let search = WorkspaceSearch(); let before = search.revision
        search.result = WorkspaceSearchResult(hits: [], truncated: true); search.query = "new"
        XCTAssertNotEqual(search.revision, before); XCTAssertNil(search.result)
        let queryRevision = search.revision; search.wholeWord = true; XCTAssertNotEqual(search.revision, queryRevision)
    }
    @MainActor func testWorkspaceSearchRefusesDirtySourceWithoutNavigation() async throws {
        // Contract: .hickory-source/frontends/contract.md
        let workspace = Workspace(); workspace.engine = try Engine(address: "http://127.0.0.1:1")
        let file = FileNode(name: "search.txt", path: "search.txt", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "é😀 target", hash: "base"))
        buffer.text += " changed"; workspace.buffers[file.path] = buffer
        await workspace.openSearchHit(WorkspaceSearchHit(path: file.path, line: 1, text: "é😀 target", column: 7, sourceHash: nativeSourceHash("é😀 target"), generatedBy: nil))
        XCTAssertTrue(workspace.search.notice.contains("Search source changed")); XCTAssertNil(workspace.active)
        XCTAssertEqual(buffer.text, "é😀 target changed"); XCTAssertTrue(buffer.dirty)
    }

    @MainActor func testNextProblemCombinesBuildAndProviderReportsAndRetainsStaleSource() async throws {
        let path = "Source.cs", source = "first\nprovider\nthird\n"
        let identity = String(repeating: "a", count: 32)
        let config = URLSessionConfiguration.ephemeral
        config.protocolClasses = [ResponseProtocol.self]
        let session = URLSession(configuration: config)
        let engine = try Engine(address: "http://127.0.0.1:1", session: session)
        let previousResponses = ResponseProtocol.responsesByPath
        let previousStatus = ResponseProtocol.status
        let previousHeaders = ResponseProtocol.responseHeaders
        let previousHook = ResponseProtocol.beforeResponse
        defer {
            session.invalidateAndCancel()
            ResponseProtocol.responsesByPath = previousResponses
            ResponseProtocol.status = previousStatus
            ResponseProtocol.responseHeaders = previousHeaders
            ResponseProtocol.beforeResponse = previousHook
            ResponseProtocol.resetRequests()
        }
        func report(_ line: Int) -> [String: Any] {
            ["path": path, "line": line, "column": 2, "severity": "error", "code": "CS0103",
             "message": "Compiler error", "source_hash": nativeSourceHash(source)]
        }
        func saved(_ text: String) throws -> Data {
            try JSONSerialization.data(withJSONObject: ["path": path, "content": text, "hash": "saved"])
        }
        ResponseProtocol.status = 200
        ResponseProtocol.responseHeaders = ["Content-Type": "application/json"]
        ResponseProtocol.beforeResponse = nil
        ResponseProtocol.responsesByPath = [
            "/api/file": try saved(source),
            "/api/project-members/build-diagnostics": try JSONSerialization.data(withJSONObject: [
                "done": true, "diagnostics": [report(1), report(3)]
            ])
        ]
        let workspace = Workspace()
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: source, hash: "saved"))
        buffer.selectSourceRange = { [weak buffer] range, text in
            guard let buffer, exactUTF8(buffer.text, text) else { return false }
            buffer.selection = range
            return true
        }
        workspace.engine = engine
        workspace.sourceWorkspaceID = identity
        workspace.rootFiles = [file]
        workspace.buffers[path] = buffer
        let language = NativeLanguage(engine: engine, buffer: buffer)
        buffer.language = language
        defer { language.close() }
        let range = ["start": ["line": 1, "character": 1], "end": ["line": 1, "character": 2]]
        language.diagnostics = decodeNativeDiagnostics(["uri": languageURI(path), "version": 1,
            "diagnostics": [["message": "Provider report", "severity": 2, "range": range]]],
            source: source, expectedVersion: 1)
        language.diagnosticSource = source
        workspace.readBuildProblems(manifest: "App.csproj", terminal: "term-" + String(repeating: "b", count: 32),
                                    engine: engine, workspace: identity)
        for _ in 0..<80 {
            if workspace.completedBuildProblems.count == 2 { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(workspace.completedBuildProblems.count, 2)
        await workspace.navigateProblem(1)
        XCTAssertEqual(workspace.currentSemanticLocation(), SemanticLocation(uri: languageURI(path), line: 0, character: 1))
        await workspace.navigateProblem(1)
        XCTAssertEqual(workspace.currentSemanticLocation(), SemanticLocation(uri: languageURI(path), line: 1, character: 1))
        await workspace.navigateProblem(1)
        XCTAssertEqual(workspace.currentSemanticLocation(), SemanticLocation(uri: languageURI(path), line: 2, character: 1))
        await workspace.navigateProblem(-1)
        XCTAssertEqual(workspace.currentSemanticLocation(), SemanticLocation(uri: languageURI(path), line: 1, character: 1))

        language.diagnosticSource = ""
        let selection = buffer.selection
        ResponseProtocol.responsesByPath["/api/file"] = try saved(source + "// changed externally")
        ResponseProtocol.resetRequests()
        await workspace.navigateProblem(1)
        XCTAssertTrue(workspace.showProblems)
        XCTAssertEqual(ResponseProtocol.requestCount("/api/file"), 1)
        XCTAssertEqual(buffer.selection, selection)
        XCTAssertEqual(buffer.text, source)
    }

    @MainActor func testSemanticProblemsRetirePositionsWhenSourceChanges() throws {
        // Contract: .hickory-source/frontends/contract.md
        let file = FileNode(name: "problem.py", path: "problem.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "value = 1", hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://127.0.0.1:1"), buffer: buffer); buffer.language = service; defer { service.close() }
        let workspace = Workspace(); workspace.buffers[file.path] = buffer
        let range: [String: Any] = ["start": ["line": 0, "character": 1], "end": ["line": 0, "character": 5]]
        service.diagnostics = decodeNativeDiagnostics(["uri": "hick:///problem.py", "version": 1, "diagnostics": [["message": "issue", "severity": 2, "range": range]]], source: buffer.text, expectedVersion: 1)
        service.diagnosticSource = buffer.text
        XCTAssertEqual(workspace.problems.count, 1); XCTAssertTrue(workspace.problems[0].current)
        XCTAssertEqual(nextWorkspaceProblem(workspace.problems, current: nil, direction: 1)?.location?.character, 1)
        buffer.text += " changed"; XCTAssertEqual(workspace.problems.count, 1); XCTAssertFalse(workspace.problems[0].current)
        XCTAssertNil(nextWorkspaceProblem(workspace.problems, current: nil, direction: 1))
        service.diagnostics = decodeNativeDiagnostics(["uri": "hick:///problem.py", "diagnostics": [["message": "unversioned", "range": range]]], source: buffer.text, expectedVersion: 1)
        service.diagnosticSource = buffer.text; XCTAssertFalse(workspace.problems[0].current); XCTAssertNil(workspace.problems[0].location)
    }

    func testSemanticNavigationTrailBranchesAndRetainsCarets() {
        // Contract: .hickory-source/frontends/contract.md
        func point(_ name: String, _ line: Int = 0) -> SemanticLocation { SemanticLocation(uri: "hick:///\(name).py", line: line, character: 0) }
        var trail = NavigationTrail(); trail.record(from: point("a"), to: point("b")); trail.record(from: point("b"), to: point("c"))
        XCTAssertEqual(trail.step(-1, current: point("c"))?.path, "b.py")
        XCTAssertEqual(trail.step(1, current: point("b", 7))?.path, "c.py")
        XCTAssertEqual(trail.step(-1, current: point("c"))?.line, 7)
        trail.record(from: point("b", 7), to: point("d")); XCTAssertFalse(trail.canForward)
        let count = trail.entries.count; trail.record(from: point("d"), to: point("d")); XCTAssertEqual(trail.entries.count, count)
        for index in 0..<300 { trail.record(from: nil, to: point(String(index))) }
        XCTAssertEqual(trail.entries.count, 256); XCTAssertNil(trail.step(1, current: nil))
    }

    func testSemanticSymbolsAndCallTreesRetainNamesAndAuthoredPositions() {
        // Contract: .hickory-source/frontends/contract.md
        let range: [String: Any] = ["start": ["line": 2, "character": 4], "end": ["line": 2, "character": 8]]
        let values: [[String: Any]] = [["name": "Outer", "selectionRange": range, "children": [["name": "Inner", "range": ["start": ["line": 3, "character": 6]]]]], ["name": "Other", "location": ["uri": "hick:///other.py", "range": range]], ["from": ["name": "Caller", "uri": "hick:///call.py", "selectionRange": range]]]
        let locations = semanticLocations(values, defaultURI: "hick:///source.py")
        XCTAssertEqual(locations.map(\.name), ["Outer", "Inner", "Other", "Caller"])
        XCTAssertEqual(locations.map(\.line), [2, 3, 2, 2]); XCTAssertEqual(locations[2].path, "other.py")
        XCTAssertEqual(SemanticQuery.outline.method, "textDocument/documentSymbol")
        XCTAssertEqual(SemanticQuery.symbols.method, "workspace/symbol")
    }
    func testSemanticLocationSafetyAndNormalization() {
        // Contract: .hickory-source/frontends/contract.md
        XCTAssertEqual(SemanticLocation(uri: "hick:///src/my%20file.py", line: 2, character: 4).path, "src/my file.py")
        XCTAssertEqual(SemanticLocation(uri: "hick:///literal%2520.py", line: 0, character: 0).path, "literal%20.py")
        XCTAssertEqual(SemanticLocation(uri: "hick:///name%3F%23.py", line: 0, character: 0).path, "name?#.py")
        for uri in ["hick:/main.py", "hick:///a?", "file:///etc/passwd", "hick-output:///main.py", "hick://host/main.py", "hick:///../secret", "hick:///%2e%2e/secret", "hick:///a%5Cb", "hick:///a%00b", "hick:///a?context=old", "hick:///a#old"] {
            XCTAssertNil(SemanticLocation(uri: uri, line: 0, character: 0).path, uri)
        }
        let range: [String: Any] = ["start": ["line": 2, "character": 4], "end": ["line": 2, "character": 8]]
        let direct: [String: Any] = ["uri": "hick:///a.py", "range": range]
        let link: [String: Any] = ["targetUri": "hick:///a.py", "targetSelectionRange": range]
        XCTAssertEqual(semanticLocations([direct, link]), [SemanticLocation(uri: "hick:///a.py", line: 2, character: 4)])
        XCTAssertTrue(semanticLocations(["uri": "hick:///a.py"]).isEmpty)
        XCTAssertEqual(SemanticQuery.allCases.count, 11)
        XCTAssertEqual(SemanticQuery.supertypes.method,"textDocument/prepareTypeHierarchy");XCTAssertEqual(SemanticQuery.supertypes.hierarchyFollowup,"typeHierarchy/supertypes");XCTAssertEqual(SemanticQuery.subtypes.hierarchyFollowup,"typeHierarchy/subtypes")
    }

    @MainActor func testSemanticNavigationRetiresStaleSourceAndSelection() throws {
        // Contract: .hickory-source/frontends/contract.md
        let file = FileNode(name: "main.py", path: "main.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "value = 1\nprint(value)", hash: "base"))
        let language = NativeLanguage(engine: try Engine(address: "http://127.0.0.1:1"), buffer: buffer)
        let location = SemanticLocation(uri: "hick:///other.py", line: 0, character: 0)
        var opened = 0; var current: (() -> Bool)?
        buffer.openSemanticLocation = { _, guardResult in opened += 1; current = guardResult }
        language.locations = [location]; language.locationSource = buffer.text; language.locationSelection = buffer.selection
        buffer.selection = NSRange(location: 1, length: 0); language.open(location); XCTAssertEqual(opened, 0)
        buffer.selection = language.locationSelection; buffer.text += "\n# changed"; language.open(location); XCTAssertEqual(opened, 0)
        language.locationSource = buffer.text; language.open(location); XCTAssertEqual(opened, 1)
        XCTAssertEqual(current?(), true)
        buffer.selection = NSRange(location: 1, length: 0)
        XCTAssertEqual(current?(), false)
        buffer.selection = language.locationSelection
        let local = SemanticLocation(uri: "hick:///main.py", line: 0, character: 2)
        language.locations = [local]; var selected: NSRange?
        buffer.selectSourceRange = { range, source in XCTAssertEqual(source, buffer.text); selected = range; return true }
        language.open(local); XCTAssertEqual(selected, NSRange(location: 2, length: 0))
        XCTAssertTrue(buffer.dirty); XCTAssertEqual(opened, 1)
        language.close(); language.open(local); XCTAssertEqual(opened, 1)
    }

    @MainActor func testAgentReadingScopeKeepsHostSnapshot() throws {
        let session = AgentSession()
        session.captureContext = {
            ["buffers": [["path": "open.md", "content": "Synthetic edit snapshot"]]]
        }
        let request = try XCTUnwrap(session.liveAgentContext())
        XCTAssertEqual(request["live"] as? Bool, true)
        let buffers = try XCTUnwrap(request["buffers"] as? [[String: String]])
        XCTAssertEqual(buffers.first?["content"], "Synthetic edit snapshot")
        let projection = try XCTUnwrap(request["projection"] as? [String: Any])
        XCTAssertEqual(projection["version"] as? Int, 1)
        XCTAssertEqual((projection["documents"] as? [Any])?.count, 0)
        XCTAssertEqual((projection["observations"] as? [Any])?.count, 0)
    }

    @MainActor func testAgentMessagesUseLiterateBuffersWithoutFileOwnership() {
        // Contract: .hickory-source/frontends/contract.md
        let session = AgentSession()
        session.prompt = "# Draft\n\n**Hello**"
        let draft = session.draft
        session.provider = "claude-subscription"; session.model = "sonnet"; session.effort = "high"
        XCTAssertTrue(session.draft === draft)
        XCTAssertEqual(session.prompt, "# Draft\n\n**Hello**")
        XCTAssertFalse(draft.readOnly); XCTAssertNil(draft.file.doc_id)
        let message = session.document("old-user", "# Previous question")
        XCTAssertTrue(message.readOnly); XCTAssertNil(message.file.doc_id)
        XCTAssertTrue(session.document("old-user", "# Previous question") === message)
        XCTAssertEqual(message.text, "# Previous question")
    }

    @MainActor func testEmptyCSVAndFormattedMarkdownRetainExactEditRanges() throws {
        // Contract: .hickory-source/frontends/contract.md
        let empty = try XCTUnwrap(inlineTables(computeInlineMarkup("", path: "empty.csv")).first)
        XCTAssertEqual(empty.range, NSRange(location: 0, length: 0))
        #if os(macOS)
        let file = FileNode(name: "empty.csv", path: "empty.csv", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "", hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; defer { window.contentView = nil }
        buffer.inlineMarkup = computeInlineMarkup("", path: file.path); buffer.renderMarkup?()
        XCTAssertTrue(editor.applyTableEdit(NativeSourceEdit(range: empty.range, text: "first"), source: ""))
        XCTAssertEqual(buffer.text, "first")
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, "")
        #endif
        let formatted = "<" + "!-- hickory-table-formats: B2:USD --" + ">\n| A | B |\n| --- | --- |\n| x | 2 |"
        let table = try XCTUnwrap(inlineTables(computeInlineMarkup(formatted, path: "table.md")).first)
        XCTAssertEqual((formatted as NSString).substring(with: table.range), formatted)
    }
    func testStructuralTablePresentationAndDeclaredFormulaLanguage() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "<h:table language=\"python\" header=\"false\">\n1,=A1+1\n</h:table>\nAfter"
        let parsed = computeInlineMarkup(source, path: "table.md")
        let table = try XCTUnwrap(inlineTables(parsed).first)
        XCTAssertEqual(inlineTableAttribute("language", table: table, source: source), "python")
        XCTAssertEqual(inlineTableAttribute("header", table: table, source: source), "false")
        let changed = source.replacingOccurrences(of: "1,=A1+1", with: "1,=A1+1\n2,=A2+1")
        let grid = try XCTUnwrap(inlineTables(tablePresentation(parsed, source: changed)).first)
        XCTAssertEqual((changed as NSString).substring(with: grid.range), "1,=A1+1\n2,=A2+1")
        XCTAssertTrue(changed.hasSuffix("</h:table>\nAfter"))
        let csv = "1,2\n"
        let standalone = try XCTUnwrap(inlineTables(computeInlineMarkup(csv, path: "data.csv")).first)
        XCTAssertNil(inlineTableAttribute("language", table: standalone, source: csv))
    }

    func testRichMarkupFollowsLineShiftsBeforeParsing() throws {
        let source = [
            "Before 😀", "", "> First", "> Second", "", "| A | B |", "| --- | --- |", "| x | 2 |", "",
            "An equation $x^2$.", "", "<h:diagram>", "graph TD; A-->B", "</h:diagram>", "",
            "```python", "return 42", "```", "", "```diff", "+new", "```"
        ].joined(separator: "\n")
        let parsed = computeInlineMarkup(source, path: "blocks.md")
        let before = source as NSString
        XCTAssertEqual(parsed.equations.count, 1)
        XCTAssertEqual(parsed.diagrams.count, 1)
        XCTAssertEqual(inlineTables(parsed).count, 1)
        XCTAssertEqual(parsed.blockLines.filter { $0.quoteStart != nil }.count, 2)
        XCTAssertTrue(parsed.marks.contains { $0.kind == "syntax-keyword" })
        XCTAssertTrue(parsed.marks.contains { $0.kind == "diff-add" })

        let insertion = "\r\n"
        let moved = tablePresentation(parsed, source: insertion + source)
        let shift = insertion.utf16.count
        XCTAssertEqual(moved.equations.map(\.id), parsed.equations.map { $0.id + shift })
        XCTAssertEqual(moved.diagrams.map(\.line), parsed.diagrams.map { $0.line + 1 })
        XCTAssertEqual(inlineTables(moved).map(\.id), inlineTables(parsed).map { $0.id + shift })
        XCTAssertEqual(moved.blockLines.compactMap(\.quoteStart), parsed.blockLines.compactMap(\.quoteStart).map { $0 + shift })
        XCTAssertEqual(moved.marks.map { ($0.range.location - shift) }, parsed.marks.map { $0.range.location })
        let restored = tablePresentation(moved, source: source)
        XCTAssertEqual(restored.equations.map(\.renderedRange), parsed.equations.map(\.renderedRange))
        XCTAssertEqual(restored.marks.map { before.substring(with: $0.range) }, parsed.marks.map { before.substring(with: $0.range) })

        let changed = tablePresentation(parsed, source: source.replacingOccurrences(of: "x^2", with: "z^3"))
        XCTAssertTrue(changed.equations.isEmpty)
        XCTAssertEqual(changed.diagrams.count, 1)
        XCTAssertTrue(changed.debug.code.isEmpty)
        XCTAssertTrue(changed.links.isEmpty)
    }

    func testTablePresentationSurvivesPendingParse() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "# Before\n\n| A | B |\n| --- | --- |\n| café 😀 | 2 |\n\nAfter"
        let parsed = computeInlineMarkup(source, path: "table.md")
        let table = try XCTUnwrap(inlineTables(parsed).first)
        for changed in ["\n" + source, source + "\n", source.replacingOccurrences(of: "| 2 |", with: "| 300 |"), source.replacingOccurrences(of: "| 2 |", with: "|  |") ] {
            let pending = tablePresentation(parsed, source: changed)
            let grid = try XCTUnwrap(inlineTables(pending).first)
            XCTAssertEqual(grid.height, table.height)
            XCTAssertEqual(grid.rows.count, table.rows.count)
            XCTAssertEqual(grid.rows[1][0].value, "café 😀")
            XCTAssertTrue(pending.debug.code.isEmpty, "Presentation cannot invent fresh debugger ownership")
            XCTAssertTrue(pending.equations.isEmpty)
        }
        for newline in ["\n", "\r\n"] {
            let original = source.replacingOccurrences(of: "\n", with: newline)
            let parsed = computeInlineMarkup(original, path: "table.md")
            let before = try XCTUnwrap(inlineTables(parsed).first)
            let caret = before.range.location - newline.utf16.count
            let changed = (original as NSString).replacingCharacters(in: NSRange(location: caret, length: 0), with: newline)
            let pending = tablePresentation(parsed, source: changed)
            let grid = try XCTUnwrap(inlineTables(pending).first)
            XCTAssertEqual(grid.range, NSRange(location: before.range.location + newline.utf16.count, length: before.range.length))
            XCTAssertEqual((changed as NSString).substring(with: grid.range), (original as NSString).substring(with: before.range))
            XCTAssertEqual(grid.rows.first?.first?.line, (before.rows.first?.first?.line ?? 0) + 1)
        }
    }
    #if os(macOS)
    @MainActor func testSharedSpreadsheetWebKitGuardsSourceAndNativeUndo() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "1,2\n3,4\n"
        let file = FileNode(name: "grid.csv", path: "grid.csv", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let table = try XCTUnwrap(inlineTables(computeInlineMarkup(source, path: file.path)).first)
        let sourceWindow = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        sourceWindow.contentView = editor.scroll
        let coordinator = NativeTableCoordinator(table: table, source: source, buffer: buffer, onReady: {})
        let resource = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Sources/Resources/math.html")
        let view = makeNativeTableView(coordinator, resource: resource)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = view
        defer { coordinator.mounted = false; view.stopLoading(); view.configuration.userContentController.removeScriptMessageHandler(forName: "table"); window.orderOut(nil); sourceWindow.orderOut(nil) }
        func pump(_ condition: () -> Bool) {
            let deadline = Date().addingTimeInterval(8)
            while !condition() && Date() < deadline { RunLoop.current.run(until: Date().addingTimeInterval(0.02)) }
        }
        func evaluate(_ script: String) throws -> Any? {
            var result: Result<Any?, Error>?
            view.evaluateJavaScript(script) { value, error in result = error.map(Result.failure) ?? .success(value) }
            pump { result != nil }
            return try XCTUnwrap(result).get()
        }
        pump { coordinator.ready }
        let diagnostic = try? evaluate("JSON.stringify({url:location.href,mode:globalThis.hickoryTableMode,bridge:typeof globalThis.hickoryTable,body:document.body?.className,scripts:[...document.scripts].map(s=>s.src)})")
        XCTAssertTrue(coordinator.ready, "The bundled shared spreadsheet must load inside actual WKWebView: \(String(describing: diagnostic))")
        guard coordinator.ready else { return }
        func selectedCells(_ script: String) throws -> Int? {
            _ = try evaluate(script + "; null")
            return try evaluate("document.querySelectorAll('.table-panel__cell--within').length") as? Int
        }
        // Exercise the grid loaded in WKWebView before checking its write bridge.
        XCTAssertEqual(try selectedCells("document.querySelector('.table-panel__gutter').click()"), 2)
        XCTAssertEqual(try selectedCells("document.querySelector('.table-panel__head').click()"), 2)
        let drag = """
            var cells = document.querySelectorAll('.table-panel__cell');
            cells[0].dispatchEvent(new MouseEvent('mousedown', {bubbles:true, button:0}));
            cells[0].dispatchEvent(new MouseEvent('mouseout', {bubbles:true, relatedTarget:cells[3]}));
            window.dispatchEvent(new MouseEvent('mouseup'));
            """
        XCTAssertEqual(try selectedCells(drag), 4)
        XCTAssertEqual(try evaluate("document.querySelectorAll('.table-fill-handle').length") as? Int, 1)
        XCTAssertEqual(buffer.text, source)
        let wrong = "window.webkit.messageHandlers.table.postMessage({kind:'change',revision:'obsolete',source:'wrong'})"
        try evaluate(wrong + "; null")
        XCTAssertEqual(buffer.text, source)
        let event: [String: Any] = ["kind": "change", "revision": coordinator.revision, "source": "9,2\n3,40"]
        let json = String(data: try JSONSerialization.data(withJSONObject: event), encoding: .utf8)!
        try evaluate("window.webkit.messageHandlers.table.postMessage(" + json + "); null")
        pump { buffer.text != source }
        XCTAssertEqual(buffer.text, "9,2\n3,40\n")
        // A delayed parser may still offer the old shorter range. Only the
        // exact range from this host's acknowledged edit can authorize a repeat.
        coordinator.update(table: table, source: buffer.text)
        let second: [String: Any] = ["kind": "change", "revision": coordinator.revision, "source": "9,2\n3,400"]
        let next = String(data: try JSONSerialization.data(withJSONObject: second), encoding: .utf8)!
        try evaluate("window.webkit.messageHandlers.table.postMessage(" + next + "); null")
        pump { buffer.text == "9,2\n3,400\n" }
        XCTAssertEqual(buffer.text, "9,2\n3,400\n")
        editor.text.undoManager?.undo()
        editor.text.undoManager?.undo()
        XCTAssertEqual(buffer.text, source)
    }
    @MainActor func testMountedSpreadsheetRestoresWritesAndCalculatesFirstFormula() throws {
        let source = "# Before\n\n| A | B |\n| --- | --- |\n| 2 | 3 |\n| 4 | total |\n\nAfter"
        let file = FileNode(name: "grid.md", path: "grid.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [ResponseProtocol.self]
        let session = URLSession(configuration: configuration)
        let engine = try Engine(address: "http://spreadsheet.invalid", session: session)
        buffer.startupObservation = StartupSourceObservation(origin: engine.origin, root: "/fixture", workspace: nil)
        ResponseProtocol.resetRequests()
        ResponseProtocol.status = 200
        ResponseProtocol.responsesByPath = [
            "/api/formula/languages": Data(#"{"languages":["python","javascript"]}"#.utf8),
            "/api/formula/evaluate": Data(#"{"values":{"B3":"6"},"errors":{}}"#.utf8),
        ]
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 650, height: 450), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.orderFront(nil)
        defer { window.orderOut(nil); session.invalidateAndCancel(); ResponseProtocol.responsesByPath = [:] }

        func findWebView(_ view: NSView) -> WKWebView? {
            (view as? WKWebView) ?? view.subviews.lazy.compactMap(findWebView).first
        }
        func pump(_ condition: () -> Bool) {
            let deadline = Date().addingTimeInterval(8)
            while !condition() && Date() < deadline { RunLoop.current.run(until: Date().addingTimeInterval(0.02)) }
        }
        func evaluate(_ view: WKWebView, _ script: String) throws -> Any? {
            var result: Result<Any?, Error>?
            view.evaluateJavaScript(script) { value, error in result = error.map(Result.failure) ?? .success(value) }
            pump { result != nil }
            return try XCTUnwrap(result, script).get()
        }
        func waitFor(_ view: WKWebView, _ script: String, file: StaticString = #filePath, line: UInt = #line) -> Bool {
            var matched = false
            pump { matched = (try? evaluate(view, script)) as? Bool == true; return matched }
            XCTAssertTrue(matched, "\(script) at \(view.url?.path ?? "no resource URL")", file: file, line: line)
            return matched
        }

        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        buffer.renderMarkup?()
        pump { findWebView(editor.text) != nil }
        let view = try XCTUnwrap(findWebView(editor.text))
        let bridge = try XCTUnwrap(view.navigationDelegate as? NativeTableCoordinator)
        let roots = [Bundle.main.resourceURL, Bundle(for: MathCoordinator.self).resourceURL, Bundle(for: Self.self).resourceURL]
        _ = try XCTUnwrap(bridge.allowedURL, "Spreadsheet resource roots: \(roots)")
        guard waitFor(view, "!!document.querySelector('.table-panel__cell')") else {
            XCTFail("Navigation for \(String(describing: bridge.allowedURL)), ready \(bridge.ready), attached \(view.window != nil), loading \(view.isLoading)")
            return
        }

        let selectCell = "document.querySelector('[data-row=\"2\"][data-column=\"1\"]').click(); null"
        let formulaEnabled = "!document.querySelector('.table-panel__formula').disabled"
        _ = try evaluate(view, "document.querySelector('.table-panel__gutter').click(); null")
        guard waitFor(view, "document.querySelector('.table-panel__formula').disabled") else { return }
        buffer.receiptEngine = engine
        buffer.startupObservation = nil
        // The representable normally grants editability to the mounted text view.
        editor.text.isEditable = !buffer.readOnly
        guard waitFor(view, formulaEnabled),
              waitFor(view, "!!document.querySelector('option[value=javascript]')") else { return }
        _ = try evaluate(view, selectCell)

        // Enter above the table moves its anchor immediately and keeps its
        // bytes and WebView through the pending parse.
        let tableRange = try XCTUnwrap(editor.text.tableRanges.first)
        let caret = NSRange(location: tableRange.location - 1, length: 0)
        editor.text.setSelectedRange(caret)
        XCTAssertTrue(editor.textView(editor.text, doCommandBy: #selector(NSResponder.insertNewline(_:))))
        XCTAssertEqual(buffer.text, (source as NSString).replacingCharacters(in: caret, with: "\n"))
        XCTAssertEqual(editor.text.tableRanges, [NSRange(location: tableRange.location + 1, length: tableRange.length)])
        pump { exactUTF8(buffer.inlineMarkup.source, buffer.text) }
        XCTAssertTrue(exactUTF8(buffer.inlineMarkup.source, buffer.text))
        XCTAssertTrue(findWebView(editor.text) === view)
        guard waitFor(view, formulaEnabled) else { return }
        _ = try evaluate(view, """
        const field = document.querySelector('.table-panel__formula');
        Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(field, '=sum(A2:A3)');
        field.dispatchEvent(new Event('input', { bubbles: true }));
        null;
        """)
        XCTAssertEqual(ResponseProtocol.requestCount("/api/formula/evaluate"), 0)
        _ = try evaluate(view, """
        document.querySelector('.table-panel__formula').dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
        null;
        """)
        guard waitFor(view, "document.querySelector('[data-row=\"2\"][data-column=\"1\"]').textContent === '6'") else { return }
        let request = try XCTUnwrap(ResponseProtocol.requestBodies("/api/formula/evaluate").last)
        XCTAssertEqual(request["language"] as? String, "python")
        XCTAssertEqual((request["rows"] as? [[String]])?.last, ["4", "=sum(A2:A3)"])
        XCTAssertTrue(buffer.text.contains("| 4 | =sum(A2:A3) |"))
    }
    @MainActor func testMountedTableSharesSourceNumberGutter() throws {
        let source = "Before\n\n| A | B |\n| --- | --- |\n| One | 1 |\n| Two | 2 |\n| Three | 3 |\n\nAfter"
        let file = FileNode(name: "grid.md", path: "grid.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 640, height: 420),
                              styleMask: [.titled], backing: .buffered, defer: false)
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.contentView = host
        window.makeKeyAndOrderFront(nil)
        defer { window.orderOut(nil) }

        func findWebView(_ view: NSView) -> WKWebView? {
            (view as? WKWebView) ?? view.subviews.lazy.compactMap(findWebView).first
        }
        func placement() -> NativeTableNumberPlacement? {
            buffer.tableNumberGutters.values.compactMap { $0() }.first
        }
        func wait(_ condition: () -> Bool) {
            let deadline = Date().addingTimeInterval(8)
            while !condition() && Date() < deadline { RunLoop.current.run(until: Date().addingTimeInterval(0.02)) }
        }
        func evaluate(_ view: WKWebView, _ script: String) throws -> Any? {
            var result: Result<Any?, Error>?
            view.evaluateJavaScript(script) { value, error in result = error.map(Result.failure) ?? .success(value) }
            wait { result != nil }
            return try XCTUnwrap(result).get()
        }

        buffer.renderMarkup?()
        wait { placement()?.rows.count == 4 && buffer.visibleDebugLines.contains { $0.line == 7 } }
        let web = try XCTUnwrap(findWebView(host), "No spreadsheet mounted in the language editor")
        let diagnostic = try evaluate(web, """
            JSON.stringify({external: document.querySelector('#formula').className,
              rowCount: document.querySelectorAll('tbody tr').length,
              grid: document.querySelector('.table-panel__scroll')?.getBoundingClientRect(),
              innerHeight, attached: !!globalThis.hickoryTable})
            """)
        let grid = try XCTUnwrap(placement(),
                                 "Gutter enabled \(buffer.presentsTableNumberGutter), registered \(buffer.tableNumberGutters.count), JS \(String(describing: diagnostic))")
        XCTAssertEqual(grid.rows.map(\.id), [1, 2, 3, 4])
        XCTAssertEqual(grid.sourceLines, 2...6)
        let visibleNumbers = buffer.visibleDebugLines.filter { !grid.replaces($0) }.map(\.line)
        XCTAssertTrue(visibleNumbers.contains(1) && visibleNumbers.contains(7))
        XCTAssertFalse(visibleNumbers.contains(2))
        let containment = "getComputedStyle(document.querySelector('.table-panel__scroll')).overscrollBehaviorY"
        XCTAssertEqual(try evaluate(web, containment) as? String, "contain")
        let css = "getComputedStyle(document.querySelector('.table-panel__gutter')).display"
        XCTAssertEqual(try evaluate(web, css) as? String, "none")
        let firstRow = try XCTUnwrap(
            try evaluate(web, "document.querySelector('.table-panel__grid tbody tr').getBoundingClientRect().top - document.querySelector('.table-panel__grid-anchor').getBoundingClientRect().top") as? Double)
        XCTAssertEqual(grid.rows[0].top, firstRow, accuracy: 0.5)
        let before = try XCTUnwrap(buffer.visibleDebugLines.first { $0.line == 1 })
        let after = try XCTUnwrap(buffer.visibleDebugLines.first { $0.line == 7 })
        let clip = try XCTUnwrap(web.enclosingScrollView?.contentView)
        func topInViewport() -> CGFloat {
            let bounds = web.convert(web.bounds, to: clip)
            return clip.isFlipped ? bounds.minY - clip.bounds.minY : clip.bounds.maxY - bounds.maxY
        }
        func hitsTable(_ y: CGFloat) -> Bool {
            guard let editor = web.superview else { return false }
            let point = CGPoint(x: web.bounds.midX, y: web.isFlipped ? y : web.bounds.height - y)
            let target = editor.hitTest(web.convert(point, to: editor.superview))
            return target === web || target?.isDescendant(of: web) == true
        }
        XCTAssertFalse(hitsTable(before.y + before.height / 2 - topInViewport()))

        grid.selectRow(3)
        wait { placement()?.rows.contains { $0.id == 3 && $0.selected } == true }
        XCTAssertTrue(placement()?.rows.contains { $0.id == 3 && $0.selected } == true)
        let geometry = try XCTUnwrap(try evaluate(web, """
            ['.table-panel__bar', '.table-panel__head', '.table-panel__actions'].flatMap(selector => {
              const element = document.querySelector(selector);
              const bounds = element.getBoundingClientRect();
              return [bounds.top, bounds.bottom];
            })
            """) as? [Double])
        XCTAssertEqual(geometry.count, 6)
        let visible = try evaluate(web, """
            ['.table-panel__bar', '.table-panel__actions'].map(s => getComputedStyle(document.querySelector(s)).visibility)
            """)
        XCTAssertEqual(visible as? [String], ["visible", "visible"])
        XCTAssertEqual(topInViewport() + geometry[0], before.y, accuracy: 0.75)
        XCTAssertEqual(topInViewport() + geometry[1], before.y + before.height, accuracy: 0.75)
        XCTAssertLessThanOrEqual(geometry[1], geometry[2] + 0.75)
        XCTAssertEqual(topInViewport() + geometry[4], after.y, accuracy: 0.75)
        XCTAssertEqual(topInViewport() + geometry[5], after.y + after.height, accuracy: 0.75)
        let formulaY = (geometry[0] + geometry[1]) / 2
        let actionsY = (geometry[4] + geometry[5]) / 2
        wait { hitsTable(formulaY) && hitsTable(actionsY) }
        XCTAssertTrue(hitsTable(formulaY))
        XCTAssertTrue(hitsTable(actionsY))
        XCTAssertEqual(buffer.visibleDebugLines.first { $0.line == 1 }, before)
        XCTAssertEqual(buffer.visibleDebugLines.first { $0.line == 7 }, after)
        XCTAssertEqual(buffer.text, source)

        // An overflow scrollbar would consume almost the entire source line.
        // Constrain the strip and check that focus can reach its far edge.
        let actionFit = try evaluate(web, """
            const toolbar = document.querySelector('.table-panel__actions');
            toolbar.style.maxWidth = '140px';
            const bounds = toolbar.getBoundingClientRect();
            const contentTop = bounds.top + toolbar.clientTop;
            const contentBottom = contentTop + toolbar.clientHeight;
            const buttons = Array.from(toolbar.querySelectorAll('button, select'));
            const fit = buttons.every(control => {
              const rect = control.getBoundingClientRect();
              return rect.top >= contentTop - 0.5 && rect.bottom <= contentBottom + 0.5;
            });
            [fit, toolbar.clientHeight >= bounds.height - 2.5, toolbar.scrollWidth > toolbar.clientWidth];
            """)
        XCTAssertEqual(actionFit as? [Bool], [true, true, true])
        _ = try evaluate(web, "document.querySelector('.table-panel__size').focus(); null;")
        let actionScroll = "document.querySelector('.table-panel__actions').scrollLeft > 0"
        wait { (try? evaluate(web, actionScroll)) as? Bool == true }
        XCTAssertEqual(try evaluate(web, actionScroll) as? Bool, true)
        _ = try evaluate(web, "document.activeElement.blur(); null;")
        wait { !hitsTable(formulaY) && !hitsTable(actionsY) }
        XCTAssertFalse(hitsTable(formulaY))
        XCTAssertFalse(hitsTable(actionsY))

        _ = try evaluate(web, """
            const scroll = document.querySelector('.table-panel__scroll');
            scroll.style.height = '68px';
            scroll.scrollTop = 30;
            null;
            """)
        wait { placement()?.rows.first?.id == 2 }
        let scrolled = try XCTUnwrap(placement())
        XCTAssertEqual(scrolled.rows.first?.id, 2)
        let stickyHeaderBottom = try XCTUnwrap(
            try evaluate(web, "document.querySelector('.table-panel__head').getBoundingClientRect().bottom - document.querySelector('.table-panel__grid-anchor').getBoundingClientRect().top") as? Double)
        XCTAssertEqual(scrolled.band.lowerBound, stickyHeaderBottom, accuracy: 0.5)

        let draft = source + "!"
        let end = NSRange(location: source.utf16.count, length: 0)
        XCTAssertTrue(buffer.applySourceEdits?([NativeSourceEdit(range: end, text: "!")], source) == true)
        XCTAssertEqual(buffer.text, draft)
        // Simulate a background scan that has not published the new source.
        buffer.refreshInline(using: { _, _, _ in InlineSnapshot(source: source) })
        XCTAssertNotNil(placement(), "Ready numbers must survive an unrelated edit before the next parse")
        XCTAssertTrue(try evaluate(web, "!document.querySelector('.table-panel__readonly')") as? Bool == true)
        XCTAssertTrue(findWebView(host) === web)
        buffer.inlineMarkup = computeInlineMarkup(draft, path: file.path)

        buffer.sourceTable = (draft as NSString).range(of: "| A").location
        buffer.renderMarkup?()
        wait { placement() == nil && buffer.visibleDebugLines.contains { $0.line == 2 } }
        XCTAssertNil(placement())
        XCTAssertTrue(buffer.visibleDebugLines.contains { $0.line == 2 })
    }

    func testGutterProjectionKeepsIntactRowsDuringAnEdit() throws {
        let source = "Before\nOriginal\nKeep\nAfter"
        let starts = try XCTUnwrap(inlineSourceCoordinates(source)).starts
        let split = NativeGutterLineProjection(previous: source, starts: starts,
                                               current: "Before\nChanged\nNew\nKeep\nAfter")
        XCTAssertEqual(split.line(0), 0)
        XCTAssertNil(split.line(1))
        XCTAssertEqual(split.line(2), 3)
        XCTAssertEqual(split.line(3), 4)

        let merged = NativeGutterLineProjection(previous: source, starts: starts,
                                                current: "Before\nOriginalKeep\nAfter")
        XCTAssertNil(merged.line(1))
        XCTAssertNil(merged.line(2))
        XCTAssertEqual(merged.line(3), 2)
    }

    @MainActor func testEnterAndBackgroundPresentationKeepTableAndViewport() throws {
        // Contract: .hickory-source/frontends/contract.md
        for hasTable in [false, true] {
            let table = hasTable ? "| A | B |\n| --- | --- |\n| café 😀 | 2 |\n\n" : ""
            let source = "# Workbook\n\n" + table + String(repeating: "ordinary source line\n", count: 150) + "<h:file path=\"x.py\">\ndef main():\n    print(1)\n</h:file>\n" + String(repeating: "tail\n", count: 150)
            let file = FileNode(name: "scroll.md", path: "scroll.md", dir: false)
            let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
            let editor = MacEditor(buffer)
            let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
            window.contentView = editor.scroll
            buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
            let caret = NSMaxRange((source as NSString).range(of: "    print(1)"))
            editor.text.setSelectedRange(NSRange(location: caret, length: 0)); editor.text.scrollRangeToVisible(editor.text.selectedRange())
            for _ in 0..<3 {
                XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("insertNewline:")))
                XCTAssertEqual(editor.text.tableRanges.count, hasTable ? 1 : 0, "A pending parse must not reveal a table")
                let viewport = editor.scroll.contentView.bounds.origin
                buffer.inlineMarkup = computeInlineMarkup(buffer.text, path: file.path); buffer.renderMarkup?()
                XCTAssertEqual(editor.scroll.contentView.bounds.origin.y, viewport.y, accuracy: 1)
            }
            editor.text.undoManager?.undo()
            XCTAssertEqual(editor.text.string, buffer.text)
        }
    }
    #endif
    func testMarkdownHeadingFoldsRespectLiteralBodies() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "# A\nintro 😀\n## B\nbody\n```python\n# comment\n```\n<h:file path=\"x.py\">\n# literal\n</h:file>\n## C\nlast\nNext\n====\nend"
        let folds = simpleFoldRanges(source, markdown: true)
        XCTAssertEqual(folds.map(\.line), [0, 2, 10, 12])
        let text = source as NSString
        XCTAssertEqual(NSMaxRange(folds[0].range), text.range(of: "Next").location - 1)
        XCTAssertEqual(text.substring(with: folds[1].range), "\nbody\n```python\n# comment\n```\n<h:file path=\"x.py\">\n# literal\n</h:file>")
        XCTAssertTrue(simpleFoldRanges("# comment\nbody").isEmpty)
        XCTAssertTrue(simpleFoldRanges("```python\n# comment\nbody", markdown: true).isEmpty)
    }
    func testPatchHunkFoldsKeepHeadersAndHideAllBodyRows() throws {
        let rows = [
            "```patch id=\"update\"", "--- a/x.py", "+++ b/x.py", "@@ -1,2 +1,3 @@",
            " def greet():", "-    return 1", "+    value = 2", "+    return value",
            "@@ -8 +9 @@", "-old()", "+new()", #"\ No newline at end of file"#, "```",
        ]
        for newline in ["\n", "\r\n"] {
            let source = rows.joined(separator: newline)
            let folds = simpleFoldRanges(source, markdown: true)
            XCTAssertEqual(folds.map(\.line), [3, 8])
            XCTAssertEqual(folds.map { (source as NSString).substring(with: $0.range) }, [
                newline + rows[4...7].joined(separator: newline),
                newline + rows[9...11].joined(separator: newline),
            ])
        }
    }

    func testTestOnlyProviderOffersBreakpointsWithoutStandaloneLaunch() {
        let code = "val answer = 42"
        for (path, source, line) in [
            ("Checks.KT", code, 0),
            ("Tests.md", "<h:file path=\"src/test/kotlin/Checks.kt\">\n\(code)\n</h:file>", 1),
        ] {
            let context = inlineDebugContext(source, path: path)
            XCTAssertEqual(Set(context.code.keys), Set([line]))
            XCTAssertTrue(context.launch.isEmpty)
        }
        XCTAssertEqual(inlineDebugContext("let answer = 42", path: "main.fs").launch[0], "main.fs")
    }

    func testFSharpScriptsOfferRunWithoutDebug() {
        let script = "printfn \"Hello\""
        let authored = "<h:file path=\"scripts/Main.FSX\">\n" + script + "\n</h:file>"
        for (path, source, target) in [("Main.FSX", script, "Main.FSX"), ("Notes.md", authored, "scripts/Main.FSX")] {
            let context = inlineDebugContext(source, path: path)
            XCTAssertEqual(context.runOnly, [0: target])
            XCTAssertTrue(context.launch.isEmpty)
            XCTAssertTrue(context.code.isEmpty)
            XCTAssertEqual(inlineDebugPath(source, path: path, line: 0, launch: true, run: true), target)
            XCTAssertNil(inlineDebugPath(source, path: path, line: 0, launch: true))
        }
    }

    @MainActor func testWorkbookBreakpointIsVisibleBeforeDebuggerLaunch() throws {
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent()
        let path = "workbook.md"
        let source = try String(contentsOf: root.appendingPathComponent("examples/simple-ui/workbook.md"), encoding: .utf8)
        let buffer = DocumentBuffer(file: FileNode(name: path, path: path, dir: false),
                                    text: FileText(path: path, content: source, hash: "workbook"))
        let debugger = NativeDebugger(engine: try Engine(address: "http://127.0.0.1:1"))
        defer { debugger.close() }
        let context = inlineDebugContext(source, path: path)
        let rows = source.components(separatedBy: "\n")
        let body = try XCTUnwrap(rows.firstIndex { $0.contains("discounted =") })
        let added = try XCTUnwrap(rows.firstIndex { $0.hasPrefix("+    print") })
        let displayOnly = try XCTUnwrap(rows.lastIndex { $0.hasPrefix("+    print") })
        XCTAssertEqual(context.code[body], "generated/coupon.py")
        XCTAssertEqual(context.code[added], "generated/coupon.py")
        let unchanged = try XCTUnwrap(rows.firstIndex { $0.hasPrefix("     total =") })
        let literal = try XCTUnwrap(rows.firstIndex { $0.contains("literal text</script>") })
        let fence = try XCTUnwrap(context.recorded.values.first { $0.contains(literal) })
        XCTAssertEqual(context.code[unchanged], "generated/coupon.py")
        XCTAssertEqual(context.code[literal], "fence:\(fence.opening)")
        XCTAssertNil(context.code[displayOnly])
        debugger.toggle(buffer, line: body)
        debugger.toggle(buffer, line: added)
        XCTAssertEqual(debugger.breakpointMarkers(buffer).compactMap { $0["line"] as? Int }, [body, added])
        XCTAssertEqual(debugger.breakpointMarkers(buffer).compactMap { $0["state"] as? String }, ["pending", "pending"])
        let sibling = DocumentBuffer(file: buffer.file, text: FileText(path: path, content: source, hash: "workbook"))
        XCTAssertTrue(debugger.breakpointMarkers(sibling).isEmpty)
        debugger.toggle(buffer, line: body)
        XCTAssertEqual(debugger.breakpointMarkers(buffer).compactMap { $0["line"] as? Int }, [added])
    }

    @MainActor func testLiveWorkbookContextAndFenceDebug() async throws {
        let variables = ProcessInfo.processInfo.environment
        guard let origin = variables["HICKORY_WORKBOOK_TEST_ORIGIN"],
              let root = variables["HICKORY_WORKBOOK_TEST_ROOT"] else {
            throw XCTSkip("Start the isolated workbook fixture to run the native debugger.")
        }
        let relativePath = "workbook-demo/workbook.md"
        let file = URL(fileURLWithPath: root).appendingPathComponent(relativePath)
        let source = try String(contentsOf: file, encoding: .utf8)
        let rows = source.components(separatedBy: "\n")
        let buffer = DocumentBuffer(file: FileNode(name: "workbook.md", path: relativePath, dir: false),
                                    text: FileText(path: relativePath, content: source, hash: nativeSourceHash(source)))
        let engine = try Engine(address: origin)
        let debugger = NativeDebugger(engine: engine)
        defer { debugger.close() }

        func waitFor(_ condition: () -> Bool) async throws {
            for _ in 0..<200 {
                if condition() || ["unavailable", "failed"].contains(debugger.status) { break }
                try await Task.sleep(for: .milliseconds(50))
            }
            XCTAssertTrue(condition(), "\(debugger.status) · \(debugger.message)")
        }

        let patch = try XCTUnwrap(rows.firstIndex { $0.hasPrefix("+++ b/generated/coupon.py") })
        let context = try XCTUnwrap(rows.firstIndex { $0.hasPrefix("     total =") })
        debugger.toggle(buffer, line: context)
        await debugger.prepare(buffer, line: patch)
        try await waitFor { debugger.status == "paused" }
        debugger.step("continue")
        try await waitFor { debugger.status == "finished" }
        let patchTerminal = try XCTUnwrap(debugger.terminalID)
        let patchScreen = try await engine.terminalScreen(patchTerminal)
        XCTAssertTrue(patchScreen.contains("Coupon receipt: 1880 cents"))

        let print = try XCTUnwrap(rows.firstIndex { $0.contains("literal text</script>") })
        let fence = try XCTUnwrap(inlineDebugContext(source, path: "workbook.md").recorded.values.first { $0.contains(print) })
        debugger.toggle(buffer, line: print)
        await debugger.prepare(buffer, line: fence.opening)
        try await waitFor { debugger.status == "paused" }
        debugger.step("continue")
        try await waitFor { debugger.status == "finished" }
        let fenceTerminal = try XCTUnwrap(debugger.terminalID)
        XCTAssertNotEqual(fenceTerminal, patchTerminal)
        let output = try await engine.terminalScreen(fenceTerminal)
        XCTAssertTrue(output.contains("literal text</script>"))
        XCTAssertTrue(output.contains("This line is stderr."))

        var terminal: String?
        await debugger.prepare(buffer, line: fence.opening, run: { terminal = $0 })
        XCTAssertEqual(debugger.status, "idle")
        XCTAssertNotNil(terminal)
        try await waitFor { buffer.terminalOutput[fence.closing]?.contains("This line is stderr.") == true }
        XCTAssertEqual(try String(contentsOf: file, encoding: .utf8), source)
        XCTAssertFalse(FileManager.default.fileExists(atPath: file.deletingLastPathComponent().appendingPathComponent("generated").path))
    }

    func testGitComparisonProjectsReplacementsAndEndOfFileDeletions() throws {
        let lines = try XCTUnwrap(GitEditorComparison.changes(from: "first\nold\nlast\n", to: "first\nnew\n"))
        XCTAssertNil(lines[0])
        XCTAssertEqual(lines[1]?.removed, ["old", "last"])
        XCTAssertEqual(lines[1]?.added, "new")
        let deletion = try XCTUnwrap(GitEditorComparison.changes(from: "first\nlast\n", to: "first\n"))
        XCTAssertEqual(deletion[1]?.removed, ["last"])
        XCTAssertNil(deletion[1]?.added)
        XCTAssertNotNil(GitEditorComparison.changes(from: "first\n", to: "first")?[0])
        XCTAssertNotNil(GitEditorComparison.changes(from: "é", to: "e\u{301}")?[0])
    }

    func testAgentCommentsAddressOnlyPatchChanges() {
        let source = [
            "```diff", "--- a/a.py", "+++ b/a.py", "@@ -1,2 +1,2 @@",
            " context", "-old", "+new", "```", "+Unrelated prose",
        ].joined(separator: "\n")
        let debug = inlineDebugContext(source, path: "agent.md")
        XCTAssertEqual(debug.recordedPatchLines, [5: 0, 6: 0])
        XCTAssertTrue(debug.code.isEmpty)
        XCTAssertTrue(inlineDebugContext(source.components(separatedBy: "\n").prefix(7).joined(separator: "\n"), path: "agent.md")
            .recordedPatchLines.isEmpty)
    }

    func testDiagramLinksStayInsideWorkspace() {
        // Contract: .hickory-source/frontends/contract.md
        XCTAssertEqual(diagramFilePath("../src/main.swift", relativeTo: "docs/design.md"), "src/main.swift")
        XCTAssertEqual(diagramFilePath("space%20name.md", relativeTo: "docs/design.md"), "docs/space name.md")
        for href in ["../../outside", "https://example.com", "javascript:alert(1)", "/tmp/file", "%2fetc/passwd", "..\\file"] {
            XCTAssertNil(diagramFilePath(href, relativeTo: "docs/design.md"))
        }
    }
    func testDiagramDiscoveryKeepsLiteralExamplesAndUnicodeSafe() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "😀\n```xml\n<h:diagram>ignored</h:diagram>\n```\n<h:file path=\"x.xml\">\n<h:diagram>also ignored</h:diagram>\n</h:file>\n<h:diagram renderer=\"graph\">{\"topology\":{\"nodes\":[]}}</h:diagram>\n<h:diagram>graph TD; A-->B</h:diagram>"
        let snapshot = computeInlineMarkup(source, path: "diagram.md")
        XCTAssertEqual(snapshot.diagrams.map(\.renderer), ["graph", "mermaid"])
        XCTAssertEqual(snapshot.diagrams.map(\.line), [7, 8])
        for diagram in snapshot.diagrams { XCTAssertTrue((source as NSString).substring(with: diagram.range).hasPrefix("<h:diagram")) }
        let pending = tablePresentation(snapshot, source: "prefix\n" + source)
        XCTAssertEqual(pending.diagrams.count, 2)
        XCTAssertEqual(pending.diagrams[0].range.location, snapshot.diagrams[0].range.location + 7)
    }
    #if os(macOS)
    @MainActor func testDiagramPreviewReservesInlineSpaceAndRevealsSource() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "Before\n<h:diagram renderer=\"graph\">\n{\"topology\":{\"nodes\":[]}}\n</h:diagram>\nAfter"
        let file = FileNode(name: "diagram.md", path: "diagram.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 500), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        let diagram = try XCTUnwrap(buffer.inlineMarkup.diagrams.first)
        let host = try XCTUnwrap(editor.text.subviews.first { $0 is NSHostingView<NativeDiagramPreview> })
        XCTAssertEqual(host.frame.height, 80)
        buffer.diagramSizes[diagram.id] = CGSize(width: 200, height: 48); buffer.renderMarkup?()
        XCTAssertEqual(host.frame.height, 48, "Small diagrams reserve only measured content")
        let manager = try XCTUnwrap(editor.text.layoutManager), container = try XCTUnwrap(editor.text.textContainer)
        let after = (source as NSString).range(of: "After")
        let rect = manager.boundingRect(forGlyphRange: manager.glyphRange(forCharacterRange: after, actualCharacterRange: nil), in: container)
        XCTAssertGreaterThanOrEqual(rect.minY + editor.text.textContainerOrigin.y, host.frame.maxY)
        editor.text.setSelectedRange(NSRange(location: diagram.range.location, length: 0)); editor.text.deleteBackward(nil)
        XCTAssertEqual(buffer.text, source)
        buffer.sourceTable = diagram.id
        XCTAssertFalse(editor.text.subviews.contains { $0 is NSHostingView<NativeDiagramPreview> })
        XCTAssertEqual(buffer.text, source)
        buffer.sourceTable = nil
        XCTAssertTrue(editor.text.subviews.contains { $0 is NSHostingView<NativeDiagramPreview> })
    }
    #endif
    func testExpectationsShareTerminalPreviewWithoutScanningLiteralExamples() {
        let source = "<h:exec>\necho hi\n<h:diagram>inert</h:diagram>\n<h:expect>\nhi\n</h:expect>\n</h:exec>\n<h:expect/>\n<h:file path=\"example.md\">\n<h:expect>inert</h:expect>\n</h:file>"
        let blocks = computeInlineMarkup(source, path: "book.md").diagrams
        XCTAssertEqual(blocks.map(\.renderer), ["terminal", "terminal"])
        XCTAssertEqual(blocks.first?.body, "hi\n"); XCTAssertEqual(blocks.last?.body, "")
        XCTAssertEqual((source as NSString).substring(with: blocks[0].range), "<h:expect>\nhi\n</h:expect>")
    }
    func testContainerShellSyntax() {
        let source = "<h:container name=\"dev\">\n# setup\necho \"ready\"\n</h:container>"
        let marks = inlineSyntaxMarks(source, path: "workbook.md")
        XCTAssertTrue(marks.contains { $0.kind == "syntax-comment" })
        XCTAssertTrue(marks.contains { $0.kind == "syntax-string" })
        XCTAssertFalse(computeInlineMarkup(source, path: "workbook.md").marks.contains { $0.kind == "heading" })
    }
    func testFencedCodeHasLocalSyntaxWithoutInventedFileContext() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "def is prose here 😀\r\n   ```python\r\ndef coupon():\r\n    return \"café 😀\" # note\r\n```\r\n```unknown\r\ndef literal(): pass\r\n```"
        let snapshot = computeInlineMarkup(source, path: "workbook.md")
        let text = source as NSString
        let syntax = snapshot.marks.filter { $0.kind.hasPrefix("syntax-") }
        XCTAssertEqual(syntax.filter { $0.kind == "syntax-keyword" }.map { text.substring(with: $0.range) }, ["def", "return"])
        XCTAssertTrue(syntax.contains { $0.kind == "syntax-string" && text.substring(with: $0.range) == "\"café 😀\"" })
        XCTAssertTrue(syntax.contains { $0.kind == "syntax-comment" })
        XCTAssertEqual(snapshot.debug.code, [2: "fence:1", 3: "fence:1"])
        XCTAssertEqual(snapshot.debug.launch, [1: "fence:1"])
        let links = computeInlineMarkup("[Workbook](workbook.md)\n`[literal](ignore.md)`", path: "project.md").links
        XCTAssertEqual(links.map(\.href), ["workbook.md"])
        XCTAssertEqual(workspaceLinkTarget("orders.py#L9", relativeTo: "sample/workbook.md")?.line, 8)
        XCTAssertNil(workspaceLinkTarget("%2e%2e/%2e%2e/private", relativeTo: "sample/workbook.md"))
    }
    func testPatchAndPathFenceOfferOnlyOwnedCodeCandidates() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "<hick:project/>\n<hick:file id=\"base\" path=\"x.py\">\nprint(1)\n</hick:file>\n```patch id=\"change\" after=\"base\"\n--- a/x.py\n+++ b/x.py\n@@ -1 +1 @@\n-print(1)\n+print(\"café 😀\")\n```\n```python path=\"other.py\"\nprint(3)\n```\n```diff\n--- a/fake.py\n+++ b/fake.py\n@@ -1 +1 @@\n-a\n+b\n```"
        let snapshot = computeInlineMarkup(source, path: "workbook.md")
        XCTAssertEqual(snapshot.debug.launch[6], "x.py")
        XCTAssertEqual(snapshot.debug.code[9], "x.py")
        XCTAssertNil(snapshot.debug.code[8])
        XCTAssertNil(snapshot.debug.code[7])
        XCTAssertEqual(snapshot.debug.launch[11], "other.py")
        XCTAssertEqual(snapshot.debug.code[12], "other.py")
        XCTAssertNil(snapshot.debug.launch[16])
        XCTAssertNil(snapshot.debug.code[19])
        XCTAssertTrue(snapshot.marks.contains { $0.kind == "diff-add" })
        XCTAssertTrue(snapshot.marks.contains { $0.kind == "syntax-string" && (source as NSString).substring(with: $0.range) == "\"café 😀\"" })
        let headerLookingAddition = "```patch\n+++ b/x.py\n@@ -0,0 +1,1 @@\n+++ b/fake.py\n```"
        XCTAssertEqual(inlineDebugContext(headerLookingAddition, path: "p.md").code[3], "x.py")
        XCTAssertNil(inlineDebugContext(headerLookingAddition, path: "p.md").launch[3])
    }
    func testSharedSmartEnterFixtures() throws {
        // Contract: .hickory-source/frontends/contract.md
        let apps = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let rules = try SimpleEnterRules(data: Data(contentsOf: apps.appendingPathComponent("simple-contract/enter-rules.json")))
        let data = try Data(contentsOf: apps.appendingPathComponent("simple-contract/enter-cases.json"))
        let fixtures = try XCTUnwrap(JSONSerialization.jsonObject(with: data) as? [String: [[String: String]]])["cases"]!
        for item in fixtures {
            let before = item["before"]! as NSString, marker = before.range(of: "¦")
            let source = before.replacingCharacters(in: marker, with: "")
            let plan = smartEnter(source, range: NSRange(location: marker.location, length: 0), path: item["path"]!, unit: item["unit"]!, mode: item["mode"]!, rules: rules)
            let updated = (source as NSString).replacingCharacters(in: plan.range, with: plan.text)
            let marked = (updated as NSString).replacingCharacters(in: NSRange(location: plan.caret, length: 0), with: "¦")
            XCTAssertEqual(marked, item["after"], item["name"]!)
        }
        let long = String(repeating: "x\n", count: 32769) + "if ok:"
        XCTAssertEqual(smartEnter(long, range: NSRange(location: long.utf16.count, length: 0), path: "x.py", unit: "    ", mode: "smart", rules: rules).text, "\n")
        XCTAssertNotNil(SimpleEnterRules.shared, "The actual native resource bundle must contain the shared rules")
    }

    func testIdentifierNavigationAndWhitespace() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "THIS_IS_ONE_WORD HTTPServer42 café😀"
        XCTAssertEqual(simpleWordOffset(source, at: 0, forward: true, pieces: false), 16)
        XCTAssertEqual(simpleWordOffset(source, at: 0, forward: true, pieces: true), 4)
        XCTAssertEqual(simpleWordOffset(source, at: 4, forward: true, pieces: true), 7)
        XCTAssertEqual(simpleWordOffset(source, at: 7, forward: false, pieces: true), 5)
        XCTAssertEqual(simpleWordOffset(source, at: 17, forward: true, pieces: true), 21)
        XCTAssertEqual(simpleWordOffset(source, at: 21, forward: true, pieces: true), 27)
        XCTAssertEqual(simpleWordOffset(source, at: 27, forward: true, pieces: true), 29)
        XCTAssertEqual(simpleWordOffset(source, at: 30, forward: true, pieces: true), 34)
        XCTAssertEqual(simpleWordOffset("E\u{301}clairCase", at: 0, forward: true, pieces: true), 7)
        XCTAssertEqual(simpleWordOffset("E\u{301}clairCase", at: 7, forward: false, pieces: true), 0)
        XCTAssertEqual(simpleWordOffset("a\r\nb", at: 3, forward: false, pieces: true), 0)
        XCTAssertEqual(simpleWordOffset("", at: 0, forward: false, pieces: true), 0)
        var selection = SimpleWordSelection()
        let a = selection.move(source, selection: NSRange(location: 0, length: 0), forward: true, extend: true, pieces: true)
        XCTAssertEqual(a, NSRange(location: 0, length: 4))
        let b = selection.move(source, selection: a, forward: true, extend: true, pieces: true)
        XCTAssertEqual(b, NSRange(location: 0, length: 7))
        XCTAssertEqual(selection.move(source, selection: b, forward: false, extend: true, pieces: true), NSRange(location: 0, length: 5))
        XCTAssertEqual(simpleNewlineText("root\r\n  café", at: 12), "\r\n  ")
        XCTAssertEqual(simpleNewlineText("  value\nnext", at: 1), "\n ")
        XCTAssertEqual(simpleBackspaceRange("root\n    child\n       ", at: 22), NSRange(location: 19, length: 3))
        XCTAssertNil(simpleBackspaceRange("word ", at: 5))
        XCTAssertNil(simpleBackspaceRange("\t", at: 1))
    }
    #if os(macOS)
    // Contract: .hickory-source/guarantees/agent/the-agent-pane-is-a-live-document/contract.md
    func testMediaEmbedsStayOutsideNavigationAndCode() {
        let source = "# Media\n\n![Picture](photo.png)\n![Clip](clip.mp4)\n`![Code](hidden.png)`\n\n[File](code.md)\n"
        let markup = computeInlineMarkup(source, path: "notes/media.md")
        XCTAssertEqual(markup.media.map(\.href), ["photo.png", "clip.mp4"])
        XCTAssertEqual(markup.links.map(\.href), ["code.md"])
    }

    @MainActor func testLocalMarkdownLinkShortcutRequiresCurrentSourceAndCaret() throws {
        let source = "😀 [Open source](../../code.kt) next\n@../first.md\n@include \"../my plan.md\"\n```md\n@literal.md\n```"
        let file = FileNode(name: "audit.md", path: "docs/literate/audit.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        var opened: [String] = []
        buffer.openDiagramFile = { opened.append($0) }
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
            styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        defer { window.orderOut(nil) }
        let view = editor.text
        XCTAssertTrue(window.makeFirstResponder(view))
        let position = (source as NSString).range(of: "code.kt").location
        view.setSelectedRange(NSRange(location: position, length: 0))
        let event = try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [.command, .shift],
            timestamp: 0, windowNumber: 0, context: nil, characters: "\r", charactersIgnoringModifiers: "\r", isARepeat: false, keyCode: 36))
        view.keyDown(with: event)
        XCTAssertEqual(opened, ["../../code.kt"])
        XCTAssertEqual(buffer.inlineMarkup.links.map(\.href), ["../../code.kt", "../first.md", "../my plan.md"])
        XCTAssertTrue(buffer.inlineMarkup.proseParagraphs.isEmpty)
        let include = (source as NSString).range(of: "@include").location
        view.setSelectedRange(NSRange(location: include, length: 0))
        view.keyDown(with: event)
        XCTAssertEqual(opened, ["../../code.kt", "../my plan.md"])
        XCTAssertEqual(view.string, source)
        XCTAssertNil(buffer.inlineLink(at: NSRange(location: position, length: 12), in: source))
        XCTAssertNil(buffer.inlineLink(at: NSRange(location: position, length: 0), in: source + "!"))
        buffer.text = source.replacingOccurrences(of: "code.kt", with: "else.kt")
        XCTAssertNil(view.linkAtCaret?())
        XCTAssertEqual(opened.count, 2)
    }

    @MainActor func testConfiguredWordKeysPreserveNativeTextAndShiftAnchor() throws {
        let key = "editor.altArrow", old = UserDefaults.standard.object(forKey: "editor.altArrow")
        defer { if let old { UserDefaults.standard.set(old, forKey: key) } else { UserDefaults.standard.removeObject(forKey: key) } }
        UserDefaults.standard.set("pieces", forKey: key)
        let view = SimpleMacTextView(); view.string = "THIS_IS_ONE_WORD"; view.setSelectedRange(NSRange(location: 0, length: 0)); view.isEditable = false
        func arrow(_ code: UInt16, shift: Bool = false) throws {
            let event = try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: shift ? [.option, .shift] : [.option], timestamp: 0, windowNumber: 0, context: nil, characters: "", charactersIgnoringModifiers: "", isARepeat: false, keyCode: code))
            view.keyDown(with: event)
        }
        try arrow(124); XCTAssertEqual(view.selectedRange(), NSRange(location: 4, length: 0))
        try arrow(124, shift: true); XCTAssertEqual(view.selectedRange(), NSRange(location: 4, length: 3))
        try arrow(123, shift: true); XCTAssertEqual(view.selectedRange(), NSRange(location: 4, length: 1))
        XCTAssertEqual(view.string, "THIS_IS_ONE_WORD")
    }
    @MainActor func testSmartEnterNativeTransactionAndModes() {
        // Contract: .hickory-source/frontends/contract.md
        let key = "editor.enterIndent", old = UserDefaults.standard.object(forKey: "editor.enterIndent")
        defer { if let old { UserDefaults.standard.set(old, forKey: key) } else { UserDefaults.standard.removeObject(forKey: key) } }
        for (mode, expected) in [("smart", "class C:\n    def f():\n        "), ("copy", "class C:\n    def f():\n    "), ("none", "class C:\n    def f():\n")] {
            UserDefaults.standard.set(mode, forKey: key)
            let source = "class C:\n    def f():", file = FileNode(name: "test.py", path: "test.py", dir: false)
            let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base")), editor = MacEditor(buffer)
            let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
            window.contentView = editor.scroll; window.makeFirstResponder(editor.text)
            editor.text.undoManager!.groupsByEvent = false
            editor.text.setSelectedRange(NSRange(location: source.utf16.count, length: 0))
            XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("insertNewline:")))
            XCTAssertEqual(buffer.text, expected, mode)
            XCTAssertEqual(editor.text.selectedRange(), NSRange(location: expected.utf16.count, length: 0))
            editor.text.undoManager!.undo(); XCTAssertEqual(buffer.text, source, mode)
            window.orderOut(nil)
        }
    }
    @MainActor func testNativeWhitespaceEditsUndo() {
        let file = FileNode(name: "test.swift", path: "test.swift", dir: false)
        let source = "root\r\n    child"
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil) }
        editor.text.setSelectedRange(NSRange(location: (source as NSString).length, length: 0))
        let undo = editor.text.undoManager!
        undo.groupsByEvent = false
        undo.beginUndoGrouping()
        XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("insertNewline:")))
        undo.endUndoGrouping()
        XCTAssertEqual(buffer.text, source + "\r\n    ")
        editor.text.breakUndoCoalescing()
        undo.beginUndoGrouping()
        XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("deleteBackward:")))
        undo.endUndoGrouping()
        XCTAssertEqual(buffer.text, source + "\r\n")
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source + "\r\n    ")
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source)
    }
    #endif

    func testDetectedIndentationAndPartialTabStops() {
        // Contract: .hickory-source/frontends/contract.md
        XCTAssertEqual(simpleIndent("root\n    one\n        two\n"), "    ")
        XCTAssertEqual(simpleIndent("root\n  one\n    two\n"), "  ")
        XCTAssertEqual(simpleIndent("root\n\tone\n\t\ttwo\n"), "\t")
        XCTAssertEqual(simpleIndent("\n   \n"), "    ")
        let source = "root\n    child\n "
        XCTAssertEqual(simpleTabText(source, at: source.utf16.count), "   ")
        XCTAssertEqual(simpleTabText(source + "   ", at: source.utf16.count + 3), "    ")
        let block = "one\ntwo"
        let edits = simpleTabEdits(block, range: NSRange(location: 0, length: block.utf16.count))
        XCTAssertEqual(edits.map(\.text), ["    ", "    "])
        XCTAssertTrue(edits.allSatisfy { $0.range.length == 0 })
    }

    @MainActor func testMarkdownBlockMarkersRevealSourceAndCopyQuoteContents() throws {
        let source = "Intro\r\n> first 😀\r\n> second\r\n\r\n+ Bullet\n7) Ordered\n- [x] Task\n```md\n> raw\n- raw\n```"
        let text = source as NSString
        let snapshot = computeInlineMarkup(source, path: "blocks.md")
        let quote = text.range(of: "> first")
        let second = text.range(of: "> second")
        let bullet = text.range(of: "+ Bullet")
        let box = text.range(of: "[x]")
        let rendered = snapshot.markdownGlyphs(carets: [])
        XCTAssertEqual(rendered[quote.location], "│".utf16.first)
        XCTAssertEqual(rendered[bullet.location], "•".utf16.first)
        XCTAssertEqual(rendered[text.range(of: "7)").location + 1], ".".utf16.first)
        XCTAssertEqual(rendered[box.location], "☑".utf16.first)
        XCTAssertNil(rendered[text.range(of: "> raw").location])
        let active = snapshot.markdownGlyphs(carets: [second.location + 3])
        XCTAssertNil(active[quote.location])
        XCTAssertNil(active[second.location])
        XCTAssertEqual(active[bullet.location], "•".utf16.first)
        XCTAssertNil(snapshot.markdownGlyphs(carets: [box.location])[box.location])
        let from = text.range(of: "first").location, to = second.location + 5
        XCTAssertEqual(snapshot.quoteContents(NSRange(location: from, length: to - from)), "first 😀\r\nsec")
        XCTAssertNil(snapshot.quoteContents(NSRange(location: 0, length: to)))
        #if os(macOS)
        let file = FileNode(name: "blocks.md", path: "blocks.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let manager = try XCTUnwrap(editor.text.layoutManager)
        let container = try XCTUnwrap(editor.text.textContainer)
        manager.ensureLayout(for: container)
        let sourceGlyph = manager.glyph(at: manager.glyphIndexForCharacter(at: quote.location))
        buffer.inlineMarkup = snapshot
        buffer.renderMarkup?()
        manager.ensureLayout(for: container)
        let quotedGlyph = manager.glyph(at: manager.glyphIndexForCharacter(at: quote.location))
        XCTAssertNotEqual(quotedGlyph, sourceGlyph)
        editor.text.setSelectedRange(NSRange(location: second.location + 3, length: 0))
        manager.ensureLayout(for: container)
        XCTAssertEqual(manager.glyph(at: manager.glyphIndexForCharacter(at: quote.location)), sourceGlyph)
        XCTAssertEqual(editor.text.string, source)
        #endif
    }

    @MainActor func testInlineFormattingCoalescesWhileAWorkerFinishes() async throws {
        actor Parser {
            private(set) var starts: [String] = []
            private var first: CheckedContinuation<Void, Never>?

            func parse(_ source: String) async -> InlineSnapshot {
                starts.append(source)
                if source == "first" {
                    // Model a Foundation call that cannot stop on cancellation.
                    await withCheckedContinuation { first = $0 }
                }
                return InlineSnapshot(source: source)
            }

            func finishFirst() {
                first?.resume()
                first = nil
            }
        }

        let parser = Parser()
        let parse: @Sendable (String, String, Int) async -> InlineSnapshot = { source, _, _ in
            await parser.parse(source)
        }
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "first", hash: "saved"))
        var published: [String] = []
        buffer.renderMarkup = { [weak buffer] in
            if let source = buffer?.currentInlineMarkup?.source { published.append(source) }
        }
        buffer.refreshInline(using: parse)
        defer { Task { await parser.finishFirst() } }
        for _ in 0..<100 {
            if await parser.starts == ["first"] { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let firstStarted = await parser.starts
        XCTAssertEqual(firstStarted, ["first"])

        buffer.text = "intermediate"
        buffer.refreshInline(using: parse)
        buffer.text = "latest"
        buffer.refreshInline(using: parse)
        try await Task.sleep(for: .milliseconds(250))
        let beforeRelease = await parser.starts
        XCTAssertEqual(beforeRelease, ["first"])
        XCTAssertTrue(published.isEmpty)
        await parser.finishFirst()

        for _ in 0..<100 {
            if published == ["latest"] { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let allStarts = await parser.starts
        XCTAssertEqual(allStarts, ["first", "latest"])
        XCTAssertEqual(published, ["latest"])
        XCTAssertEqual(buffer.currentInlineMarkup?.source, buffer.text)

        buffer.file = FileNode(name: "README.txt", path: "README.txt", dir: false)
        XCTAssertNil(buffer.currentInlineMarkup, "A path change must retire source-identical formatting.")
        buffer.inlineMarkup = InlineSnapshot(source: "obsolete")
        XCTAssertNil(buffer.currentInlineMarkup, "An unbound reading still needs an exact byte match.")
    }

    @MainActor func testLargeDocumentFormattingCanBeLimitedAndRestored() async throws {
        let source = "# Heading\n\n```cs\nreturn 1;\n```\n\n"
            + String(repeating: String(repeating: "😀", count: 50) + "\n", count: 2_000)
        let length = source.utf16.count
        XCTAssertGreaterThan(length, 200_000)
        let unlimited = computeInlineMarkup(source, path: "README.md")
        XCTAssertTrue(unlimited.marks.contains { $0.kind == "heading" })
        XCTAssertTrue(unlimited.marks.contains { $0.kind == "syntax-keyword" })
        let limited = computeInlineMarkup(source, path: "README.md", formattingLimit: length - 1)
        XCTAssertTrue(limited.marks.isEmpty)
        XCTAssertEqual(limited.source, source)
        XCTAssertEqual(limited.lineStarts, unlimited.lineStarts)
        XCTAssertEqual(computeInlineMarkup(source, path: "README.md", formattingLimit: length).marks.count, unlimited.marks.count)

        #if os(macOS)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "saved"))
        buffer.setInlineFormattingLimit(length - 1)
        let editor = MacEditor(buffer)
        let selection = NSRange(location: 2, length: 7)
        editor.text.setSelectedRange(selection)
        let storage = try XCTUnwrap(editor.text.textStorage)
        let keyword = (source as NSString).range(of: "return").location
        for (limit, size, color) in [(0, CGFloat(23), IDEEditorTheme().color(.keyword)),
                                    (length - 1, CGFloat(16), IDEEditorTheme().color(.foreground)),
                                    (0, CGFloat(23), IDEEditorTheme().color(.keyword))] {
            buffer.setInlineFormattingLimit(limit)
            for _ in 0..<100 {
                if (storage.attribute(.font, at: 2, effectiveRange: nil) as? NSFont)?.pointSize == size { break }
                try await Task.sleep(for: .milliseconds(25))
            }
            XCTAssertEqual((storage.attribute(.font, at: 2, effectiveRange: nil) as? NSFont)?.pointSize, size)
            XCTAssertEqual(storage.attribute(.foregroundColor, at: keyword, effectiveRange: nil) as? NSColor, color)
            XCTAssertEqual(editor.text.selectedRange(), selection)
            XCTAssertEqual(editor.text.string, source)
        }
        #endif
    }

    func testInlineMarkupKeepsSourceCoordinatesAndLiteralPayloads() {
        // The first byte batch ends inside an emoji. The following rows mix CRLF and LF.
        let head = String(repeating: "a", count: 16_383) + "😀\r\ne\u{0301}\u{2028}x\n"
        let boundaries = head + String(repeating: "b", count: 32_767 - head.utf16.count) + "\n\n"
        let index = computeInlineMarkup(boundaries, path: "source.md", formattingLimit: 1)
        XCTAssertEqual(index.lineStarts, [0, 16_387, 16_392, 32_768, 32_769])

        let source = "# Heading\r\n**bold** and `**literal**`\r\n| Name | Value |\r\n| --- | --- |\r\n| 😀 | a\\|b |\r\n```md\r\n# raw\r\n```\r\n<h:math>\r\nx^2\r\n</h:math>\r\n"
        let result = computeInlineMarkup(source, path: "source.md")
        XCTAssertEqual(result.source, source)
        XCTAssertEqual(inlineLineAt((source as NSString).range(of: "😀").location, starts: result.lineStarts), 4)
        XCTAssertEqual(result.marks.filter { $0.kind == "heading" }.count, 1)
        XCTAssertEqual(result.marks.filter { $0.kind == "strong" }.count, 1)
        XCTAssertEqual(result.cells.map(\.value), ["Name", "Value", "😀", "a|b"])
        XCTAssertEqual((source as NSString).substring(with: result.cells[2].range), "😀")
        XCTAssertFalse(result.cells.contains { $0.value.contains("\r") })
        XCTAssertEqual(result.equations.count, 1)
        XCTAssertEqual((source as NSString).substring(with: result.equations[0].range), "\r\nx^2\r\n")
        XCTAssertTrue(computeInlineMarkup("$5 and $6", path: "money.md").equations.isEmpty)
        let plainCode = computeInlineMarkup(source, path: "code.py")
        XCTAssertTrue(plainCode.marks.contains { $0.kind == "syntax-comment" })
        XCTAssertTrue(plainCode.marks.allSatisfy { $0.kind.hasPrefix("syntax-") })
        XCTAssertTrue(plainCode.cells.isEmpty)
        XCTAssertTrue(plainCode.equations.isEmpty)
        XCTAssertEqual(inlineCellText("a|b"), "a\\|b")
        let csv = "\nName,Value\r\n\"a,b\",\"two\nlines\"\r\nlast,"
        let cells = inlineCSVCells(csv, line: 0, offset: 10, delimiter: ",")
        XCTAssertEqual(cells.map(\.value), ["Name", "Value", "a,b", "two\nlines", "last", ""])
        XCTAssertEqual(inlineCells("| ``a|`b`` | c |", line: 0, offset: 0).count, 2)
        XCTAssertEqual(cells.last?.line, 4)
        XCTAssertEqual(inlineCellText("a,\"b", format: "csv"), "\"a,\"\"b\"")
        XCTAssertTrue(inlineCSVCells("\"unterminated", line: 0, offset: 0, delimiter: ",").isEmpty)

    }
    func testInlineSyntaxPreservesWholeTokensAndExactRanges() {
        let source = #"let letter = "🐝 class // 99" + 41.25 // return 11"#
            + "\r\nclassification packageName True true _if"
        let result = computeInlineMarkup(source, path: "test.swift")
        let original = source as NSString
        XCTAssertEqual(result.codeLines, IndexSet(integersIn: 0..<2))
        XCTAssertEqual(result.marks.map(\.kind),
                       ["syntax-keyword", "syntax-string", "syntax-number", "syntax-comment", "syntax-keyword", "syntax-keyword"])
        // The lexer includes the authored CR in a line comment's span.
        XCTAssertEqual(result.marks.map { original.substring(with: $0.range) },
                       ["let", #""🐝 class // 99""#, "41.25", "// return 11\r", "True", "true"])

        let python = #"passed = '# comment' # return 8"#
        let pythonText = python as NSString
        let marks = computeInlineMarkup(python, path: "test.py").marks
        XCTAssertEqual(marks.map(\.kind), ["syntax-string", "syntax-comment"])
        XCTAssertEqual(marks.map { pythonText.substring(with: $0.range) }, ["'# comment'", "# return 8"])
    }

    func testInlineSyntaxReuseChecksBytesAndLexerAndRebasesRanges() {
        let original = "let sample = \"é\" // return 5\r"
        let decomposed = "let sample = \"e\u{301}\" // return 5\r"
        let old = computeInlineMarkup("```swift\n" + original + "\n```\n", path: "sample.md")
        let saved = old.syntaxCache
        XCTAssertNotNil(saved.marks(for: .init(row: original, hashComments: false)))
        XCTAssertNil(saved.marks(for: .init(row: decomposed, hashComments: false)),
                     "Canonical equality would shift every later token on this row.")
        XCTAssertNil(saved.marks(for: .init(row: original, hashComments: true)))

        let updated = "Opening 🐝\r\n\r\n```swift\n" + original + "\n" + decomposed + "\n```\n"
            + "```sh\n" + original + "\n```\n"
        let reused = computeInlineMarkup(updated, path: "sample.md", syntaxCache: saved)
        let fresh = computeInlineMarkup(updated, path: "sample.md")
        XCTAssertEqual(reused.marks.map(\.kind), fresh.marks.map(\.kind))
        XCTAssertEqual(reused.marks.map(\.range), fresh.marks.map(\.range))
        XCTAssertEqual(reused.codeLines, IndexSet([3, 4, 7]))
        let text = updated as NSString
        XCTAssertEqual(reused.marks.filter { $0.kind == "syntax-comment" }.map { text.substring(with: $0.range) },
                       ["// return 5\r", "// return 5\r"])
        XCTAssertTrue(reused.marks.contains { $0.kind == "syntax-number" && text.substring(with: $0.range) == "5" })
    }

    func testGridCaretEntryUsesVisualColumnAndWholeGraphemes() {
        // Contract: .hickory-source/frontends/contract.md
        let measure: (String) -> CGFloat = { CGFloat($0.utf16.count * 5) }
        XCTAssertEqual(gridCaretOffset("a😀é", request: GridCaretRequest(x: 14), measure: measure), 3)
        XCTAssertEqual(gridCaretOffset("a😀é", request: GridCaretRequest(x: 100), measure: measure), 5)
        XCTAssertEqual(gridCaretOffset("", request: GridCaretRequest(x: 100), measure: measure), 0)
        XCTAssertEqual(gridCaretOffset("previous", request: GridCaretRequest(edge: -1), measure: measure), 8)
        XCTAssertEqual(gridCaretOffset("next", request: GridCaretRequest(edge: 1), measure: measure), 0)
    }
    #if os(macOS)
    @MainActor func testGridVerticalGoalSurvivesShortCellAndResetsOnHorizontalMotionOrEdit() async throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "| abcdefghijk | z |\n| --- | --- |\n| x | short |\n| abcdefghijklm | long |"
        let file = FileNode(name: "goal.md", path: "goal.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        buffer.applyTableEdit = { edit, expected in
            guard buffer.text == expected else { return false }
            buffer.text = (expected as NSString).replacingCharacters(in: edit.range, with: edit.text); return true
        }
        let table = try XCTUnwrap(inlineTables(computeInlineMarkup(source, path: file.path)).first)
        let host = NSHostingView(rootView: NativeTableGrid(table: table, source: source, buffer: buffer))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 400, height: 220), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host; host.layoutSubtreeIfNeeded(); defer { window.orderOut(nil); buffer.applyTableEdit = nil }
        func find(_ view: NSView) -> NSTextField? {
            if let field = view as? NSTextField, field.stringValue == "abcdefghijk" { return field }
            return view.subviews.lazy.compactMap { find($0) }.first
        }
        for _ in 0..<20 { if find(host) != nil { break }; try await Task.sleep(for: .milliseconds(10)) }
        XCTAssertTrue(window.makeFirstResponder(try XCTUnwrap(find(host))))
        func arrived(_ text: String) async throws -> NSTextView {
            for _ in 0..<30 {
                if let editor = window.firstResponder as? NSTextView, editor.string == text { return editor }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw NSError(domain: "Caret did not enter " + text, code: 1)
        }
        let first = try await arrived("abcdefghijk"); first.setSelectedRange(NSRange(location: 8, length: 0))
        first.doCommand(by: NSSelectorFromString("moveDown:"))
        let short = try await arrived("x"); XCTAssertEqual(short.selectedRange(), NSRange(location: 1, length: 0))
        short.doCommand(by: NSSelectorFromString("moveDown:"))
        let long = try await arrived("abcdefghijklm"); XCTAssertEqual(long.selectedRange(), NSRange(location: 8, length: 0))
        long.doCommand(by: NSSelectorFromString("moveUp:"))
        let shortAgain = try await arrived("x"); shortAgain.doCommand(by: NSSelectorFromString("moveLeft:"))
        XCTAssertEqual(shortAgain.selectedRange(), NSRange(location: 0, length: 0))
        shortAgain.doCommand(by: NSSelectorFromString("moveDown:"))
        let reset = try await arrived("abcdefghijklm"); XCTAssertEqual(reset.selectedRange(), NSRange(location: 0, length: 0))
        reset.doCommand(by: NSSelectorFromString("moveUp:"))
        let edited = try await arrived("x"); edited.insertText("abcde", replacementRange: NSRange(location: 0, length: 1))
        XCTAssertEqual(edited.selectedRange(), NSRange(location: 5, length: 0))
        edited.doCommand(by: NSSelectorFromString("moveDown:"))
        let afterEdit = try await arrived("abcdefghijklm"); XCTAssertEqual(afterEdit.selectedRange(), NSRange(location: 5, length: 0))
    }
    @MainActor func testGridHorizontalKeysMoveWithinTextBeforeLeavingCell() async throws {
        // Contract: .hickory-source/frontends/contract.md
        var exits: [Int] = []
        let field = GridCellField(text: .constant("abcd"), request: nil, readOnly: false, onFocus: {}, onCommit: {}, onArrow: { _, dc, _ in exits.append(dc) })
        let host = NSHostingView(rootView: field)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 200, height: 40), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host; host.layoutSubtreeIfNeeded(); defer { window.orderOut(nil) }
        func find(_ view: NSView) -> NSTextField? { (view as? NSTextField) ?? view.subviews.lazy.compactMap { find($0) }.first }
        for _ in 0..<20 { if find(host) != nil { break }; try await Task.sleep(for: .milliseconds(10)) }
        let control = try XCTUnwrap(find(host)); XCTAssertTrue(window.makeFirstResponder(control))
        let editor = try XCTUnwrap(control.currentEditor() as? NSTextView)
        editor.setSelectedRange(NSRange(location: 2, length: 0))
        editor.doCommand(by: NSSelectorFromString("moveLeft:"))
        XCTAssertEqual(editor.selectedRange(), NSRange(location: 1, length: 0)); XCTAssertTrue(exits.isEmpty)
        editor.doCommand(by: NSSelectorFromString("moveRight:"))
        XCTAssertEqual(editor.selectedRange(), NSRange(location: 2, length: 0)); XCTAssertTrue(exits.isEmpty)
        editor.setSelectedRange(NSRange(location: 1, length: 2))
        editor.doCommand(by: NSSelectorFromString("moveLeft:"))
        XCTAssertEqual(editor.selectedRange(), NSRange(location: 1, length: 0)); XCTAssertTrue(exits.isEmpty)
        editor.setSelectedRange(NSRange(location: 0, length: 0))
        editor.doCommand(by: NSSelectorFromString("moveLeft:")); XCTAssertEqual(exits, [-1])
        editor.setSelectedRange(NSRange(location: 4, length: 0))
        editor.doCommand(by: NSSelectorFromString("moveRight:")); XCTAssertEqual(exits, [-1, 1])
    }
    @MainActor func testGridArrowsTransferNativeCaretBetweenCells() async throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "| WWWW | z |\n| --- | --- |\n| iiiiiii | target |"
        let file = FileNode(name: "grid.md", path: "grid.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        let table = try XCTUnwrap(inlineTables(buffer.inlineMarkup).first)
        let host = NSHostingView(rootView: NativeTableGrid(table: table, source: source, buffer: buffer))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 400, height: 180), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host; host.layoutSubtreeIfNeeded(); defer { window.orderOut(nil) }
        func find(_ view: NSView, _ value: String) -> NSTextField? {
            if let field = view as? NSTextField, field.stringValue == value { return field }
            return view.subviews.lazy.compactMap { find($0, value) }.first
        }
        for _ in 0..<20 { if find(host, "WWWW") != nil { break }; try await Task.sleep(for: .milliseconds(10)) }
        let first = try XCTUnwrap(find(host, "WWWW"))
        XCTAssertTrue(window.makeFirstResponder(first))
        let editor = try XCTUnwrap(first.currentEditor() as? NSTextView)
        editor.setSelectedRange(NSRange(location: 1, length: 0))
        let delegate = try XCTUnwrap(first.delegate as? GridCellField.Coordinator)
        XCTAssertTrue(delegate.control(first, textView: editor, doCommandBy: NSSelectorFromString("moveDown:")))
        for _ in 0..<20 { if (window.firstResponder as? NSTextView)?.string == "iiiiiii" { break }; try await Task.sleep(for: .milliseconds(10)) }
        let destination = try XCTUnwrap(window.firstResponder as? NSTextView)
        let font = NSFont.systemFont(ofSize: 13)
        let x = ("W" as NSString).size(withAttributes: [.font: font]).width
        let expected = gridCaretOffset("iiiiiii", request: GridCaretRequest(x: x)) { ($0 as NSString).size(withAttributes: [.font: font]).width }
        XCTAssertEqual(destination.string, "iiiiiii")
        XCTAssertEqual(destination.selectedRange(), NSRange(location: expected, length: 0))
        let second = try XCTUnwrap(find(host, "iiiiiii"))
        let secondDelegate = try XCTUnwrap(second.delegate as? GridCellField.Coordinator)
        XCTAssertFalse(secondDelegate.control(second, textView: destination, doCommandBy: NSSelectorFromString("moveRight:")))
        destination.setSelectedRange(NSRange(location: 7, length: 0))
        XCTAssertTrue(secondDelegate.control(second, textView: destination, doCommandBy: NSSelectorFromString("moveRight:")))
        for _ in 0..<20 { if (window.firstResponder as? NSTextView)?.string == "target" { break }; try await Task.sleep(for: .milliseconds(10)) }
        XCTAssertEqual((window.firstResponder as? NSTextView)?.string, "target")
        XCTAssertEqual((window.firstResponder as? NSTextView)?.selectedRange(), NSRange(location: 0, length: 0))
    }
    @MainActor func testGridFieldArrowEntryCollapsesNativeSelection() async throws {
        // Contract: .hickory-source/frontends/contract.md
        let request = GridCaretRequest(edge: -1)
        let field = GridCellField(text: .constant("Café 😀"), request: request, readOnly: false, onFocus: {}, onCommit: {}, onArrow: { _, _, _ in })
        let host = NSHostingView(rootView: field)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 200, height: 40), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host; host.layoutSubtreeIfNeeded(); defer { window.orderOut(nil) }
        for _ in 0..<20 {
            if let editor = window.firstResponder as? NSTextView, editor.string == "Café 😀" {
                XCTAssertEqual(editor.selectedRange(), NSRange(location: 7, length: 0)); return
            }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTFail("The destination cell did not receive a collapsed native caret")
    }
    #endif
    func testDiffPresentationKeepsPatchTextLiteral() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "```diff\n-old **text**\n+new **text**\n```"
        let snapshot = computeInlineMarkup(source, path: "workbook.md")
        XCTAssertEqual(snapshot.marks.map(\.kind), ["diff-remove", "diff-add"])
        XCTAssertEqual(snapshot.source, source)
        XCTAssertTrue(snapshot.debug.code.isEmpty)
    }
    func testNativeAssetLayoutRetainsAppIdentityAndMath() throws {
        let app = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".app")
        defer { try? FileManager.default.removeItem(at: app) }
        let assets = app.appendingPathComponent("HickoryAssets/Resources")
        try FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
        let info = ["CFBundleIdentifier": "com.hickorydocs.asset-fixture", "CFBundleName": "AssetFixture", "CFBundlePackageType": "APPL"] as NSDictionary
        XCTAssertTrue(info.write(to: app.appendingPathComponent("Info.plist"), atomically: true))
        let html = assets.appendingPathComponent("math.html")
        try "<p>local math</p>".write(to: html, atomically: true, encoding: .utf8)
        let bundle = try XCTUnwrap(Bundle(url: app))
        XCTAssertEqual(bundle.bundleIdentifier, "com.hickorydocs.asset-fixture")
        XCTAssertEqual(nativeMathResource(roots: [], bundles: [bundle])?.resolvingSymlinksInPath(), html.resolvingSymlinksInPath())
    }
    func testResourceOnlySwiftPackageLayout() throws {
        let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: root) }
        let directory = root.appendingPathComponent("HickorySimple_HickorySimple.bundle/Contents/Resources/Resources")
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        let html = directory.appendingPathComponent("math.html")
        try "local preview".write(to: html, atomically: true, encoding: .utf8)
        XCTAssertEqual(nativeMathResource(roots: [root], bundles: []), html)
    }
    func testEquationRangesSeparateEditableBodiesFromPresentation() {
        // Contract: .hickory-source/frontends/contract.md
        let source = "Before 😀 $p(1-d)$ and $x^2$.\r\n<h:math>\r\nT = \\sum_{i=1}^{n} q_i\r\n</h:math>\r\n<h:math>x+1</h:math> after"
        let equations = computeInlineMarkup(source, path: "math.md").equations
        XCTAssertEqual(equations.count, 4)
        XCTAssertEqual(equations.map(\.displayBlock), [false, false, true, true])
        XCTAssertEqual(equationSourceCaret(equations[0], fraction: 0.5), equations[0].range.location + 3)
        XCTAssertEqual(equationSourceCaret(equations[2], fraction: 0), equations[2].range.location + 2)
        let ns = source as NSString
        XCTAssertEqual(equations.map { ns.substring(with: $0.range) }, equations.map(\.body))
        XCTAssertEqual(equations.map { ns.substring(with: $0.renderedRange) }, ["$p(1-d)$", "$x^2$", "<h:math>\r\nT = \\sum_{i=1}^{n} q_i\r\n</h:math>", "<h:math>x+1</h:math>"])
    }
    func testInstalledMacLaunchResourceBundle() throws {
        let contents = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".app/Contents")
        defer { try? FileManager.default.removeItem(at: contents.deletingLastPathComponent()) }
        let resources = contents.appendingPathComponent("Resources")
        let directory = resources.appendingPathComponent("HickorySimple_HickorySimple.bundle/Contents/Resources/Resources")
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        let html = directory.appendingPathComponent("math.html")
        try "preview".write(to: html, atomically: true, encoding: .utf8)
        XCTAssertEqual(nativeMathResource(roots: [resources], bundles: []), html)
    }
    func testMissingMathBundleDoesNotTrap() {
        // Contract: .hickory-source/frontends/contract.md
        XCTAssertNil(nativeMathResource(roots: [URL(fileURLWithPath: "/missing/" + UUID().uuidString)], bundles: []))
    }
    func testCSVGridsAndContextualCodeLines() {
        // Contract: .hickory-source/frontends/contract.md
        let csv = "Name,Note\r\nCafé,\"two\nlines\"\r\nlast,"
        let grid = inlineTables(computeInlineMarkup(csv, path: "stock.csv"))
        XCTAssertEqual(grid.count, 1)
        XCTAssertEqual(grid.first?.rows.map { $0.map(\.value) }, [["Name", "Note"], ["Café", "two\nlines"], ["last", ""]])
        let source = "| A | B |\n| --- | --- |\n| 1 | 2 |\n\n<h:table path=\"stock.csv\">\nName,Note\nPen,Blue\n</h:table>\n<h:file path=\"coupon.py\" language=\"python\">\ndef coupon():\n    return 1\n</h:file>\nProse"
        XCTAssertEqual(inlineTables(computeInlineMarkup(source, path: "workbook.md")).count, 2)
        XCTAssertNil(inlineDebugPath(source, path: "workbook.md", line: 12))
        XCTAssertNil(inlineDebugPath(source, path: "workbook.md", line: 0))
        XCTAssertEqual(inlineDebugPath(source, path: "workbook.md", line: 8, launch: true), "coupon.py")
        XCTAssertEqual(inlineDebugPath(source, path: "workbook.md", line: 10), "coupon.py")
        XCTAssertNil(inlineDebugPath("```xml\n<h:file path=\"fake.py\">\nprint(1)\n</h:file>\n```", path: "workbook.md", line: 2))
    }
    func testMarkdownTableRangesRetainCrLfUnicodeAndLiteralCode() {
        let source = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\r\nBefore 😀\r\n| A | B |\r\n| --- | ---: |\r\n| café | a\\|b |\r\nAfter\r\n```md\r\n| X | Y |\r\n| --- | --- |\r\n```\r\n</h:doc>"
        let tables = inlineTables(computeInlineMarkup(source, path: "workbook.md"))
        XCTAssertEqual(tables.count, 1)
        XCTAssertEqual(tables[0].rows.map { $0.map(\.value) }, [["A", "B"], ["café", "a|b"]])
        XCTAssertEqual((source as NSString).substring(with: tables[0].range), "| A | B |\r\n| --- | ---: |\r\n| café | a\\|b |")
        XCTAssertEqual(tableColumnName(26), "AA")
    }
    #if os(macOS)
    @MainActor func testCSVGridSourceRevealLeavesOtherTablesMounted() throws {
        // Contract: .hickory-source/frontends/contract.md
        let source = "| A | B |\n| --- | --- |\n| 1 | 2 |\n\n<h:table path=\"stock.csv\">\nName,Note\nPen,Blue\n</h:table>"
        let file = FileNode(name: "workbook.md", path: "workbook.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 700, height: 600), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; defer { window.orderOut(nil) }
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        let tables = inlineTables(buffer.inlineMarkup)
        XCTAssertEqual(editor.text.subviews.filter { $0 is NSHostingView<NativeTableGrid> }.count, 2)
        buffer.sourceTable = tables.first?.id
        XCTAssertEqual(editor.text.subviews.filter { $0 is NSHostingView<NativeTableGrid> }.count, 1)
        XCTAssertEqual(editor.text.string, source)
        buffer.sourceTable = nil
        XCTAssertEqual(editor.text.subviews.filter { $0 is NSHostingView<NativeTableGrid> }.count, 2)
        let field = NSTextField(string: "cell draft"); editor.scroll.addSubview(field)
        XCTAssertTrue(window.makeFirstResponder(field))
        let focused = try XCTUnwrap(window.firstResponder)
        XCTAssertFalse(focused === editor.text)
        let cell = try XCTUnwrap(tables.last?.rows.last?.last)
        XCTAssertTrue(buffer.applyTableEdit?(NativeSourceEdit(range: cell.range, text: inlineCellText("a,b", format: cell.format, delimiter: cell.delimiter)), source) == true)
        XCTAssertTrue(window.firstResponder === focused, "A grid commit must not move keyboard focus into hidden source")
        XCTAssertTrue(buffer.text.contains("Pen,\"a,b\""))
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source)
    }
    @MainActor func testInlineTableAnchorRejectsDeleteWithoutRevealingSource() throws {
        let source = "Before\n\n| A | B |\n| --- | --- |\n| café 😀 | 2 |\n\nAfter"
        let file = FileNode(name: "grid.md", path: "grid.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 500), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text)
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        let table = try XCTUnwrap(inlineTables(buffer.inlineMarkup).first)
        let host = try XCTUnwrap(editor.text.subviews.first { $0 is NSHostingView<NativeTableGrid> })
        for offset in [table.range.location, table.rows[1][1].range.location, NSMaxRange(table.range)] {
            editor.text.setSelectedRange(NSRange(location: offset, length: 0))
            XCTAssertTrue(editor.text.tableCaretIsHidden)
            editor.text.deleteBackward(nil); editor.text.deleteBackward(nil); editor.text.deleteForward(nil)
            XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("insertTab:")))
            XCTAssertTrue(editor.textView(editor.text, doCommandBy: NSSelectorFromString("insertNewline:")))
            XCTAssertEqual(editor.text.string, source)
            XCTAssertEqual(buffer.text, source)
            XCTAssertFalse(buffer.tableSourceVisible)
            XCTAssertTrue(host.superview === editor.text)
        }
        // A selection crossing the hidden source must not silently remove data.
        editor.text.setSelectedRange(table.range); editor.text.deleteBackward(nil)
        XCTAssertEqual(buffer.text, source)
        XCTAssertFalse(buffer.tableSourceVisible)
        // Source mode restores ordinary caret and deletion, without changing bytes itself.
        buffer.tableSourceVisible = true
        let cell = table.rows[1][1]
        editor.text.setSelectedRange(NSRange(location: NSMaxRange(cell.range), length: 0))
        XCTAssertFalse(editor.text.tableCaretIsHidden)
        editor.text.deleteBackward(nil)
        XCTAssertEqual(buffer.text, source.replacingOccurrences(of: "| 2 |", with: "|  |"))
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source)
        buffer.tableSourceVisible = false
        editor.text.setSelectedRange(NSRange(location: 1, length: 0))
        XCTAssertFalse(editor.text.tableCaretIsHidden)
        editor.text.deleteBackward(nil)
        XCTAssertEqual(buffer.text, String(source.dropFirst()))
    }
    @MainActor func testInlineGridReplacesTableLinesAndRetainsSourceUndo() throws {
        let source = "Before\n\n| A | B |\n| --- | --- |\n| café 😀 | 2 |\n\nAfter"
        let file = FileNode(name: "grid.md", path: "grid.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 500), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        XCTAssertFalse(buffer.visibleDebugLines.contains { $0.line == 3 || $0.line == 4 }, "The scanner callback must retire source-row rail entries without a scroll")
        let host = try XCTUnwrap(editor.text.subviews.first { $0 is NSHostingView<NativeTableGrid> })
        XCTAssertEqual(editor.text.string, source)
        let table = try XCTUnwrap(inlineTables(buffer.inlineMarkup).first)
        XCTAssertEqual(host.frame.height, table.height)
        let manager = try XCTUnwrap(editor.text.layoutManager), container = try XCTUnwrap(editor.text.textContainer)
        let after = (source as NSString).range(of: "After")
        let afterRect = manager.boundingRect(forGlyphRange: manager.glyphRange(forCharacterRange: after, actualCharacterRange: nil), in: container)
        XCTAssertGreaterThanOrEqual(afterRect.minY + editor.text.textContainerOrigin.y, host.frame.maxY)
        // The source rows have no separate visual height beneath the grid.
        XCTAssertLessThan(afterRect.minY + editor.text.textContainerOrigin.y - host.frame.maxY, 50)
        buffer.tableSourceVisible = true
        XCTAssertFalse(editor.text.subviews.contains { $0 is NSHostingView<NativeTableGrid> })
        XCTAssertEqual(editor.text.string, source)
        buffer.tableSourceVisible = false
        let cell = table.rows[1][1]
        let viewport = editor.scroll.contentView.bounds.origin
        XCTAssertTrue(buffer.applyTableEdit?(NativeSourceEdit(range: cell.range, text: "3"), source) == true)
        XCTAssertEqual(editor.scroll.contentView.bounds.origin, viewport)
        XCTAssertTrue(editor.text.undoManager?.canUndo == true)
        XCTAssertEqual(buffer.text, source.replacingOccurrences(of: "| 2 |", with: "| 3 |"))
        // Undo must still work after the background scan has hidden the edited rows again.
        buffer.inlineMarkup = computeInlineMarkup(buffer.text, path: file.path); buffer.renderMarkup?()
        editor.text.undoManager?.undo()
        XCTAssertEqual(buffer.text, source)
        XCTAssertFalse(editor.applySourceEdits([NativeSourceEdit(range: cell.range, text: "4")], source: source + "stale"))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        XCTAssertTrue(editor.text.subviews.contains { $0 is NSHostingView<NativeTableGrid> })
    }
    #endif
    func testRecordedOutputDecodesCachedTextAndExitEvents() throws {
        let bytes = Data(#"{"document":"demo","source_hash":"hash","blocks":[{"kind":"exec","span":[0,4],"recorded_output":"saved stdout","transcript":[{"kind":"exit","code":0}]}]}"#.utf8)
        let page = try JSONDecoder().decode(InlineReceiptPage.self, from: bytes)
        XCTAssertEqual(page.blocks.first?.recorded_output, "saved stdout")
        XCTAssertNil(page.blocks.first?.transcript?.first?.data)
    }
    #if os(macOS)
    @MainActor func testLanguageCacheKeepsAppKitColorsSelectionAndUndoWhileRefreshing() throws {
        let original = "def f():\n    return 1\n"
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: original, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = service; service.tokenSource = original
        service.tokens = [NativeSemanticToken(range: NSRange(location: 0, length: 3), kind: "keyword")]
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text)
        defer { service.close(); window.orderOut(nil) }
        XCTAssertTrue(editor.applySourceEdits([NativeSourceEdit(range: NSRange(location: 0, length: 0), text: "# 😀\n")], source: original))
        XCTAssertEqual(editor.text.string, "# 😀\n" + original)
        let selection = editor.text.selectedRange()
        buffer.renderMarkup?()
        XCTAssertEqual(editor.text.selectedRange(), selection)
        XCTAssertEqual(editor.text.textStorage?.attribute(.foregroundColor, at: 5, effectiveRange: nil) as? NSColor, IDEEditorTheme().color(.keyword))
        let darkStudio = IDEEditorTheme(studio: true, dark: true)
        editor.applyTheme(darkStudio)
        XCTAssertEqual(editor.text.selectedRange(), selection)
        XCTAssertEqual(editor.text.string, "# 😀\n" + original)
        XCTAssertEqual(editor.text.backgroundColor, darkStudio.color(.background))
        XCTAssertEqual(editor.text.textStorage?.attribute(.foregroundColor, at: 5, effectiveRange: nil) as? NSColor, darkStudio.color(.keyword))
        editor.text.undoManager?.undo()
        XCTAssertEqual(editor.text.string, original)
        XCTAssertEqual(editor.text.textStorage?.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor, darkStudio.color(.keyword))
        buffer.inlineMarkup = computeInlineMarkup(original, path: file.path)
        buffer.renderMarkup?()
        buffer.renderLanguage?([], original)
        XCTAssertEqual(editor.text.textStorage?.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor, darkStudio.color(.keyword))
        let returnOffset = (original as NSString).range(of: "return").location
        XCTAssertEqual(editor.text.textStorage?.attribute(.foregroundColor, at: returnOffset, effectiveRange: nil) as? NSColor, darkStudio.color(.keyword))
    }
    // Cached display is provisional; writes still require the exact snapshot.
    @MainActor func testLanguageCacheSurvivesEditsAndRejectsStaleCompletion() async throws {
        let original = "def f():\n    value = 1\n"
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: original, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = service
        service.tokens = [NativeSemanticToken(range: NSRange(location: 0, length: 3), kind: "keyword"), NativeSemanticToken(range: NSRange(location: 13, length: 5), kind: "variable")]
        service.tokenSource = original; service.hover = "value: int"; service.signature = "f()"
        service.diagnosticSource = original
        let item = NativeCompletion(id: 1, label: "value", detail: "", range: NSRange(location: 13, length: 5), insert: "value", source: original, selection: buffer.selection)
        service.suggestions = [item]
        defer { service.close() }
        var writes = 0
        buffer.applyLanguageCompletion = { _, _, _, _ in writes += 1; return true }
        buffer.text = "# 😀\n" + original
        XCTAssertEqual(service.tokens.map(\.range.location), [5, 18])
        XCTAssertEqual(service.hover, "value: int"); XCTAssertEqual(service.signature, "f()")
        XCTAssertEqual(service.suggestions.count, 1)
        await service.accept(item); XCTAssertEqual(writes, 0)
        // Let the real refresh task run with a closed channel: failure retains display.
        try await Task.sleep(for: .milliseconds(450))
        XCTAssertEqual(service.tokens.map(\.range.location), [5, 18])
        XCTAssertEqual(service.hover, "value: int"); XCTAssertEqual(service.suggestions.count, 1)
        // Undo/repeated edits rebase from the last displayed source, not the last server source.
        buffer.text = original
        XCTAssertEqual(service.tokens.map(\.range.location), [0, 13])
        XCTAssertEqual(rebaseNativeTokens(service.tokens, from: original, to: "def f():\n  other = 1\n").map(\.range.location), [0])
        XCTAssertEqual(rebaseNativeTokens(service.tokens, from: original, to: "def f():\n    valxue = 1\n").last?.range, NSRange(location: 13, length: 6))
        XCTAssertTrue(rebaseNativeTokens(service.tokens, from: original, to: "").isEmpty)
    }
    #endif
    func testLanguageDiagnosticPositionsRequireCurrentVersion() {
        let item: [String: Any] = ["message": "error", "range": ["start": ["line": 0, "character": 3], "end": ["line": 0, "character": 4]]]
        XCTAssertNil(decodeNativeDiagnostics(["diagnostics": [item]], source: "😀 x", expectedVersion: 2).first?.range)
        XCTAssertNil(decodeNativeDiagnostics(["version": 1, "diagnostics": [item]], source: "😀 x", expectedVersion: 2).first?.range)
        XCTAssertEqual(decodeNativeDiagnostics(["version": 2, "diagnostics": [item]], source: "😀 x", expectedVersion: 2).first?.range, NSRange(location: 3, length: 1))
        XCTAssertEqual(nativeMarkupText([["language": "python", "value": "def x()"], "detail"]), "def x()\n\ndetail")
    }
    func testNativeSearchUnicodeCapturesAndRefusals() {
        let request = NativeSearchRequest(source: "😀 NAME=12\nname=34\n", query: #"name=(\d+)"#, replacement: "$1 $$ $&", caseSensitive: false, regex: true)
        let result = nativeSearch(request)
        XCTAssertTrue(result.error.isEmpty)
        XCTAssertEqual(result.edits.map(\.range.location), [3, 11])
        XCTAssertEqual(result.edits.map(\.text), ["12 $ NAME=12", "34 $ name=34"])
        var invalid = request; invalid.query = "["; XCTAssertFalse(nativeSearch(invalid).error.isEmpty)
        var zero = request; zero.query = "^"; XCTAssertTrue(nativeSearch(zero).edits.isEmpty)
        var literal = request; literal.regex = false; literal.query = #"\n"#; XCTAssertTrue(nativeSearch(literal).edits.isEmpty)
        var many = request; many.regex = false; many.query = "a"; many.source = ExactSourceText(String(repeating: "a", count: 10_001))
        XCTAssertFalse(nativeSearch(many).error.isEmpty); XCTAssertTrue(nativeSearch(many).edits.isEmpty)
        XCTAssertFalse(validSourceEdits([NativeSourceEdit(range: NSRange(location: 4, length: 20), text: "")], length: 5))
    }
    #if os(macOS)
    @MainActor func testNativeOutputTerminalUsesBundledEmulator() async throws {
        guard ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else { throw XCTSkip("Enable the focused native WebKit witness explicitly") }
        let coordinator = MathCoordinator(); coordinator.diagramRenderer = "terminal"
        coordinator.source = "\u{1b}[31mred\u{1b}[0m\nworking\rdone   \n<img src=x>"
        let view = makeMathView(coordinator)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 400, height: 200), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = view; window.orderFront(nil); defer { view.stopLoading(); window.orderOut(nil) }
        var screen = ""
        for _ in 0..<100 {
            if coordinator.ready { screen = (try? await view.evaluateJavaScript("typeof outputTerminal === 'undefined' || !outputTerminal ? '' : Array.from({length:outputTerminal.buffer.active.length},(_,i)=>outputTerminal.buffer.active.getLine(i).translateToString(true)).join('\\n')")) as? String ?? "" }
            if screen.contains("red") && screen.contains("done") { break }
            try await Task.sleep(for: .milliseconds(50))
        }
        let status = (try? await view.evaluateJavaScript("document.getElementById('status').textContent")) as? String ?? ""
        XCTAssertTrue(screen.contains("red") && screen.contains("done"), "Terminal did not render: \(status); screen: \(screen); ready: \(coordinator.ready)")
        XCTAssertFalse(screen.contains("[stdout]")); XCTAssertFalse(screen.contains("\u{1b}"))
        let images = try await view.evaluateJavaScript("document.querySelectorAll('img').length") as? Int
        XCTAssertEqual(images, 0)
    }
    @MainActor func testNativeDiagramMeasuresContentAndOpensLinkedNode() async throws {
        // Contract: .hickory-source/frontends/contract.md
        guard ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else { throw XCTSkip("Enable the focused native WebKit witness explicitly") }
        let coordinator = MathCoordinator()
        coordinator.source = #"{"topology":{"nodes":[{"id":"a","label":"Source","href":"src/main.swift"}],"edges":[]}}"#
        coordinator.diagramRenderer = "graph"
        var measured: CGSize?, opened: String?
        coordinator.onSize = { measured = $0 }; coordinator.onLink = { opened = $0 }
        let view = makeMathView(coordinator)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 400, height: 260), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = view; window.orderFront(nil); defer { window.orderOut(nil) }
        for _ in 0..<200 { if measured != nil { break }; try await Task.sleep(for: .milliseconds(25)) }
        let size = try XCTUnwrap(measured)
        XCTAssertLessThan(size.height, 150); XCTAssertGreaterThan(size.width, 100)
        _ = try await view.evaluateJavaScript("document.querySelector('svg g[role=link]').dispatchEvent(new MouseEvent('click',{bubbles:true}))")
        for _ in 0..<40 { if opened != nil { break }; try await Task.sleep(for: .milliseconds(25)) }
        XCTAssertEqual(opened, "src/main.swift")
    }
    @MainActor func testNativeMathFlowsWithinProseAndCompactsBlocks() async throws {
        // Contract: .hickory-source/frontends/contract.md
        guard ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else { throw XCTSkip("Enable the focused native WebKit witness explicitly") }
        let source = "An inline formula: $p(1-d)$, then $x^2$.\nNext paragraph.\n<h:math>\nT = \\sum_{i=1}^{n} q_i p_i (1-d)\n</h:math>\nAfter block.\n"
        let buffer = DocumentBuffer(file: FileNode(name: "math.md", path: "math.md", dir: false), text: FileText(path: "math.md", content: source, hash: "math"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text); window.orderFront(nil)
        defer { window.orderOut(nil) }
        editor.text.setSelectedRange(NSRange(location: 3, length: 0))
        buffer.inlineMarkup = computeInlineMarkup(source, path: "math.md"); buffer.renderMarkup?()
        let equations = buffer.inlineMarkup.equations
        XCTAssertNotEqual(editor.text.textStorage?.attribute(.foregroundColor, at: equations[0].range.location, effectiveRange: nil) as? NSColor, .clear, "Pending typesetting must keep source readable")
        func host(_ equation: InlineEquation) -> NSView? { editor.text.subviews.first { $0.identifier?.rawValue == "equation:\(equation.id)" && $0.alphaValue == 1 } }
        for _ in 0..<200 {
            if equations.allSatisfy({ host($0) != nil }) { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        let inline = try XCTUnwrap(host(equations[0])), second = try XCTUnwrap(host(equations[1])), block = try XCTUnwrap(host(equations[2]))
        let manager = try XCTUnwrap(editor.text.layoutManager), container = try XCTUnwrap(editor.text.textContainer)
        func rect(_ offset: Int) -> CGRect {
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: offset, length: 1), actualCharacterRange: nil)
            return manager.boundingRect(forGlyphRange: glyph, in: container).offsetBy(dx: editor.text.textContainerOrigin.x, dy: editor.text.textContainerOrigin.y)
        }
        XCTAssertLessThan(abs(inline.frame.midY - rect(0).midY), 4, "Inline math belongs to the sentence's row")
        let comma = rect(NSMaxRange(equations[0].renderedRange))
        XCTAssertLessThan(abs(comma.midY - inline.frame.midY), 4)
        XCTAssertGreaterThanOrEqual(comma.minX, inline.frame.maxX - 2, "Following prose must not overlap the rendered formula")
        XCTAssertLessThan(comma.minX - inline.frame.maxX, 8, "No source-sized gap remains after the formula")
        XCTAssertGreaterThan(second.frame.minX, inline.frame.maxX)
        XCTAssertLessThan(inline.frame.width, 100)
        XCTAssertLessThan(block.frame.height, 90, "Block height comes from its typeset content")
        let after = rect((source as NSString).range(of: "After block.").location)
        XCTAssertGreaterThanOrEqual(after.minY, block.frame.maxY - 2)
        XCTAssertLessThan(after.minY - block.frame.maxY, 30, "Hidden math source must not leave extra rows")
        XCTAssertEqual(editor.text.string, source); XCTAssertEqual(editor.text.selectedRange(), NSRange(location: 3, length: 0))
        window.setContentSize(NSSize(width: 240, height: 400)); editor.measureDebugLines()
        for equation in equations {
            let preview = try XCTUnwrap(host(equation))
            XCTAssertGreaterThanOrEqual(preview.frame.minX, editor.text.textContainerOrigin.x - 1)
            XCTAssertLessThanOrEqual(preview.frame.maxX, editor.text.bounds.width + 1, "Wrapped math stays within the editor")
        }
        window.setContentSize(NSSize(width: 600, height: 400)); editor.measureDebugLines()
        // The first layout after double-click must already have the measured block.
        let displayEquation = equations[2]
        XCTAssertTrue(buffer.toggleEquationSource(displayEquation.id, in: source))
        XCTAssertNil(host(displayEquation))
        let sourceStyle = editor.text.textStorage?.attribute(.paragraphStyle, at: displayEquation.range.location, effectiveRange: nil) as? NSParagraphStyle
        XCTAssertEqual(sourceStyle?.alignment, .center)
        let blockSourceRect = rect(displayEquation.range.location + 1)
        let blockClick = editor.text.convert(CGPoint(x: blockSourceRect.midX, y: blockSourceRect.midY), to: nil)
        let blockEvent = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown, location: blockClick, modifierFlags: [],
                                                          timestamp: 0, windowNumber: window.windowNumber,
                                                          context: nil, eventNumber: 1, clickCount: 2, pressure: 1))
        editor.text.mouseDown(with: blockEvent)
        XCTAssertNil(buffer.sourceTable)
        let restoredBlock = try XCTUnwrap(host(displayEquation))
        XCTAssertTrue(restoredBlock === block, "Returning to the preview must reuse its measured host synchronously")
        XCTAssertEqual(editor.text.string, source)
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: 3, length: 0))
        // Source reveal is presentation only; restore the same measured inline row.
        XCTAssertFalse(buffer.toggleEquationSource(equations[0].id, in: source + "old"))
        XCTAssertTrue(buffer.toggleEquationSource(equations[0].id, in: source))
        XCTAssertNil(host(equations[0])); XCTAssertEqual(editor.text.string, source)
        let raw = rect(equations[0].range.location)
        let click = editor.text.convert(CGPoint(x: raw.midX, y: raw.midY), to: nil)
        let event = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown, location: click, modifierFlags: [],
                                                     timestamp: 0, windowNumber: window.windowNumber,
                                                     context: nil, eventNumber: 1, clickCount: 2, pressure: 1))
        editor.text.mouseDown(with: event)
        XCTAssertNil(buffer.sourceTable)
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: 3, length: 0))
        for _ in 0..<200 {
            if host(equations[0]) != nil { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertNotNil(host(equations[0]))
        // A caret inside retained math reveals it before any edit can change hidden bytes.
        editor.text.setSelectedRange(NSRange(location: equations[0].range.location, length: 0))
        editor.textViewDidChangeSelection(Notification(name: NSTextView.didChangeSelectionNotification, object: editor.text))
        XCTAssertEqual(buffer.sourceTable, equations[0].id)
        XCTAssertNil(host(equations[0]))
        // Contextual replacement still targets just the body, then native undo restores it.
        XCTAssertTrue(editor.applySourceEdits([NativeSourceEdit(range: equations[0].range, text: "p+d")], source: source))
        XCTAssertTrue(editor.text.string.contains("$p+d$"))
        editor.text.undoManager?.undo(); XCTAssertEqual(editor.text.string, source)
        // A retired typesetter cannot reinstate hidden glyphs against a different source.
        buffer.inlineMarkup = computeInlineMarkup(source, path: "math.md"); buffer.renderMarkup?()
        editor.text.insertText("prefix ", replacementRange: NSRange(location: 0, length: 0))
        try await Task.sleep(for: .milliseconds(100))
        XCTAssertEqual(editor.text.string, "prefix " + source)
        XCTAssertFalse(editor.text.subviews.contains { $0.identifier?.rawValue.hasPrefix("equation:") == true })
    }
    @MainActor func testNativePreviewFitsInlineViewport() async throws {
        // Contract: .hickory-source/frontends/contract.md
        guard ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else { throw XCTSkip("Enable the focused native WebKit witness explicitly") }
        let coordinator = MathCoordinator(); coordinator.diagramRenderer = "graph"
        coordinator.source = #"{"topology":{"nodes":[{"id":"a"}]},"layout":{"a":{"w":700,"h":350}}}"#
        let view = makeMathView(coordinator)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 360, height: 220), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = view; window.orderFront(nil); defer { view.stopLoading(); window.orderOut(nil) }
        for _ in 0..<100 { if coordinator.ready { break }; try await Task.sleep(for: .milliseconds(50)) }
        XCTAssertTrue(coordinator.ready)
        for size in [NSSize(width: 360, height: 220), NSSize(width: 180, height: 100)] {
            window.setContentSize(size)
            try await Task.sleep(for: .milliseconds(150))
            let fits = try await view.evaluateJavaScript("(() => { const r=document.querySelector('#formula svg').getBoundingClientRect(); return r.width>0 && r.height>0 && r.left>=-1 && r.top>=-1 && r.right<=innerWidth+1 && r.bottom<=innerHeight+1; })()") as? Bool
            XCTAssertEqual(fits, true, "Graph must fit a resized inline slot")
            let ratio = try await view.evaluateJavaScript("(() => { const s=document.querySelector('svg'),r=s.getBoundingClientRect();return r.width/r.height/(s.viewBox.baseVal.width/s.viewBox.baseVal.height); })()") as? Double
            XCTAssertEqual(try XCTUnwrap(ratio), 1, accuracy: 0.01)
        }
        coordinator.diagramRenderer = nil; coordinator.source = #"\frac{1}{\frac{2}{\frac{3}{4}}} + x^2"#; coordinator.display(view)
        try await Task.sleep(for: .milliseconds(150))
        let mathFits = try await view.evaluateJavaScript("(() => { const r=document.querySelector('.katex').getBoundingClientRect();return r.width>0 && r.top>=-1 && r.bottom<=innerHeight+1 && r.left>=-1 && r.right<=innerWidth+1; })()") as? Bool
        XCTAssertEqual(mathFits, true)
        coordinator.diagramRenderer = "mermaid"; coordinator.source = "graph LR; A[Start] --> B[Finish]"; coordinator.display(view)
        var diagramFits = false
        for _ in 0..<100 {
            diagramFits = (try? await view.evaluateJavaScript("(() => { const s=document.querySelector('#formula svg'); if(!s)return false; const r=s.getBoundingClientRect();return r.width>0 && r.height>0 && r.left>=-1 && r.top>=-1 && r.right<=innerWidth+1 && r.bottom<=innerHeight+1; })()")) as? Bool ?? false
            if diagramFits { break }
            try await Task.sleep(for: .milliseconds(50))
        }
        XCTAssertTrue(diagramFits, "Asynchronous Mermaid output must fit the inline slot")
    }
    @MainActor func testNativeEquationTypesetter() async throws {
        guard ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else { throw XCTSkip("Enable the focused native WebKit witness explicitly") }
        let coordinator = MathCoordinator(); coordinator.source = "x^2 + 1"
        let view = makeMathView(coordinator)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 360, height: 150), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = view; defer { view.stopLoading(); window.orderOut(nil) }
        for _ in 0..<100 { if coordinator.ready { break }; try await Task.sleep(for: .milliseconds(100)) }
        XCTAssertTrue(coordinator.ready, "Local math page did not load")
        let rendered = try await view.evaluateJavaScript("Boolean(document.querySelector('.katex'))") as? Bool
        let status = try await view.evaluateJavaScript("document.body.innerText") as? String
        XCTAssertEqual(rendered, true, "Preview URL: \(view.url?.path ?? "none"); status: \(status ?? "unavailable")")
        coordinator.source = #"\href{javascript:alert(1)}{click}"#; coordinator.display(view)
        let links = try await view.evaluateJavaScript("document.querySelectorAll('a').length") as? Int
        XCTAssertEqual(links, 0)
    }
</ui:copy>

## Check bundled faces and in-place font changes on AppKit

Check the resolved native font against each resource's PostScript name.
Open generated Markdown through the same surface to exercise the read-only
path. In an editable document, make a draft edit and scroll to a later
passage before choosing another font. Undo must still replay the draft edit
after the view lays out with the new metrics.

<ui:copy id="apple-markdown-font-tests">
    @MainActor func testBundledMarkdownFontFaces() throws {
        let theme = IDEEditorTheme()
        for face in IDEEditorTheme.ProseFace.allCases {
            XCTAssertNotNil(simpleResource(face.openSansName, withExtension: "ttf"))
            XCTAssertEqual(theme.prose(face).fontName, face.openSansName)
            XCTAssertEqual(theme.prose(face).pointSize, 16)
        }
        XCTAssertNotNil(simpleResource("OpenSans-OFL", withExtension: "txt"))
        XCTAssertEqual(theme.sourceFont(for: "Readme.MARKDOWN").fontName, "OpenSans-Regular")
        XCTAssertEqual(theme.sourceFont(for: "main.swift"), IDEEditorTheme.font)
        XCTAssertEqual(IDEEditorTheme.markdownCodeFont.pointSize, 14.4, accuracy: 0.001)
        XCTAssertEqual(IDEEditorTheme.markdownCodeFont.familyName, IDEEditorTheme.font.familyName)
        XCTAssertEqual(MarkdownProseFont(rawValue: "serif"), .serif)
        XCTAssertEqual(MarkdownProseFont(rawValue: "systemSansSerif"), .systemSansSerif)
        XCTAssertNotEqual(IDEEditorTheme(proseFont: .serif).prose().familyName,
                          IDEEditorTheme(proseFont: .systemSansSerif).prose().familyName)
    }

    @MainActor func testMarkdownFontChangeKeepsNativeEditorState() throws {
        let source = "Prose **bold** *italic* ***both*** `inline`.\n\n```\ncode body\n```\n"
            + String(repeating: "Another paragraph.\n\n", count: 80)
        let file = FileNode(name: "Readme.md", path: "Readme.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 380, height: 160),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil) }
        buffer.renderMarkup?()
        let storage = try XCTUnwrap(editor.text.textStorage)
        for (word, face) in [("Prose", "Regular"), ("bold", "Bold"), ("italic", "Italic"), ("both", "BoldItalic")] {
            let location = (source as NSString).range(of: word).location
            XCTAssertEqual((storage.attribute(.font, at: location, effectiveRange: nil) as? NSFont)?.fontName,
                           "OpenSans-" + face)
        }
        for word in ["inline", "code body"] {
            let location = (source as NSString).range(of: word).location
            XCTAssertEqual(storage.attribute(.font, at: location, effectiveRange: nil) as? NSFont, IDEEditorTheme.markdownCodeFont)
        }
        let undo = try XCTUnwrap(editor.text.undoManager)
        undo.groupsByEvent = false
        undo.beginUndoGrouping()
        XCTAssertTrue(editor.applySourceEdits([NativeSourceEdit(range: NSRange(location: 0, length: 5), text: "Draft")], source: source))
        undo.endUndoGrouping()
        let draft = buffer.text
        let selection = NSRange(location: 130, length: 3)
        editor.text.setSelectedRange(selection)

        let manager = try XCTUnwrap(editor.text.layoutManager)
        let container = try XCTUnwrap(editor.text.textContainer)
        let clip = editor.scroll.contentView
        let anchor = 500
        func anchorY() -> CGFloat {
            manager.ensureLayout(forCharacterRange: NSRange(location: anchor, length: 1))
            return manager.lineFragmentRect(forGlyphAt: manager.glyphIndexForCharacter(at: anchor), effectiveRange: nil).minY
                + editor.text.textContainerOrigin.y
        }
        manager.ensureLayout(for: container)
        clip.scroll(to: NSPoint(x: 0, y: anchorY() + 2))
        let inset = anchorY() - clip.bounds.minY
        let revision = buffer.sourceEditIdentity
        let chosen = IDEEditorTheme(proseFont: .serif)
        editor.applyTheme(chosen)
        XCTAssertEqual(storage.attribute(.font, at: 0, effectiveRange: nil) as? NSFont, chosen.prose())
        XCTAssertEqual(buffer.sourceEditIdentity, revision)
        XCTAssertEqual(buffer.text, draft)
        XCTAssertEqual(editor.text.selectedRange(), selection)
        XCTAssertEqual(anchorY() - clip.bounds.minY, inset, accuracy: 2)
        XCTAssertTrue(undo.canUndo)
        undo.undo()
        XCTAssertEqual(buffer.text, source)
    }

    @MainActor func testReadOnlyMarkdownUsesTheChosenFont() throws {
        let file = FileNode(name: "Readme.md", path: "Readme.md", dir: false, generated_by: "owner.md")
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "Read only", hash: "base"))
        let chosen = IDEEditorTheme(proseFont: .systemSansSerif)
        let editor = MacEditor(buffer, theme: chosen)
        let storage = try XCTUnwrap(editor.text.textStorage)
        XCTAssertFalse(editor.text.isEditable)
        XCTAssertEqual(storage.attribute(.font, at: 0, effectiveRange: nil) as? NSFont, chosen.prose())
        editor.applyTheme(IDEEditorTheme())
        XCTAssertFalse(editor.text.isEditable)
        XCTAssertEqual((storage.attribute(.font, at: 0, effectiveRange: nil) as? NSFont)?.fontName, "OpenSans-Regular")
        XCTAssertEqual(buffer.text, "Read only")
    }
</ui:copy>

The native table witness exercises the same mounted text view after it installs
structural markup and applies a guarded cell edit.

<ui:copy id="apple-native-mount-tests">
    @MainActor func testInlinePresentationAndCellEditPreserveNativeState() {
        let source = "# Heading\n\n| A | B |\n| --- | --- |\n| x | y |\n"
        let file = FileNode(name: "styled.md", path: "styled.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text); defer { window.orderOut(nil) }
        editor.text.setSelectedRange(NSRange(location: 2, length: 0))
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path); buffer.renderMarkup?()
        XCTAssertEqual(editor.text.string, source); XCTAssertEqual(editor.text.selectedRange().location, 2)
        XCTAssertGreaterThan((editor.text.textStorage?.attribute(.font, at: 2, effectiveRange: nil) as? NSFont)?.pointSize ?? 0, 13)
        let cell = buffer.inlineMarkup.cells.last!
        XCTAssertTrue(editor.applySourceEdits([NativeSourceEdit(range: cell.range, text: inlineCellText("a|b"))], source: source))
        XCTAssertEqual(buffer.text, source.replacingOccurrences(of: "| x | y |", with: "| x | a\\|b |"))
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source)
    }
    @MainActor func testMultipleSelectionsTypeAndUndoAtomically() {
        let source = "one one"
        let file = FileNode(name: "multi.txt", path: "multi.txt", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text); defer { window.orderOut(nil) }
        XCTAssertTrue(buffer.selectMultiple([NSRange(location: 0, length: 3), NSRange(location: 4, length: 3)], source: source))
        XCTAssertFalse(editor.textView(editor.text, shouldChangeTextIn: NSRange(location: 0, length: 3), replacementString: "two"))
        XCTAssertEqual(buffer.text, "two two"); XCTAssertEqual(buffer.multiRanges.map(\.location), [3, 7])
        editor.text.undoManager?.undo(); XCTAssertEqual(buffer.text, source)
        XCTAssertFalse(buffer.selectMultiple([NSRange(location: 0, length: 3), NSRange(location: 1, length: 3)], source: source))
    }
    @MainActor func testNativeSearchReplacementIsOneUndoAndRejectsStaleSource() {
        let source = "name=12\nname=34\n"
        let file = FileNode(name: "search.txt", path: "search.txt", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll; window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil) }
        let result = nativeSearch(NativeSearchRequest(source: source, query: #"name=(\d+)"#, replacement: "$1", caseSensitive: true, regex: true))
        XCTAssertTrue(editor.applySourceEdits(result.edits, source: source)); XCTAssertEqual(buffer.text, "12\n34\n")
        XCTAssertFalse(editor.applySourceEdits(result.edits, source: source))
        XCTAssertNotNil(editor.text.undoManager); XCTAssertTrue(editor.text.undoManager?.canUndo == true)
        editor.text.undoManager?.undo()
        XCTAssertEqual(editor.text.string, source); XCTAssertEqual(buffer.text, source)
        editor.toggleFold(0)
        XCTAssertTrue(editor.selectSourceRange(NSRange(location: 8, length: 4), source: source))
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: 8, length: 4))
    }
    #endif
    struct Fixture: Decodable { var cases: [Scenario]; var edgeCases: [EdgeCase] }
    struct EdgeCase: Decodable { var x: Double; var y: Double; var edge: String? }
    struct Scenario: Decodable { var axes: [String]?; var name: String; var steps: [Step]; var expected: [[String]] }
    struct Step: Decodable { var op: String; var group: Int?; var tab: String?; var axis: String?; var id: String?; var before: String?; var edge: String?; var target: String? }
    #if os(macOS)
    @MainActor func testFoldingPreservesSourceAndProtectsHiddenEdits() {
        let source = "func main() {\n    first()\n    second()\n}\n"
        let file = FileNode(name: "fold.swift", path: "fold.swift", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        let before = buffer.visibleDebugLines.first { $0.line == 3 }!.y
        editor.toggleFold(0)
        XCTAssertEqual(editor.text.string, source); XCTAssertEqual(buffer.text, source); XCTAssertFalse(buffer.dirty)
        XCTAssertEqual(buffer.foldedLines, [0])
        XCTAssertFalse(buffer.visibleDebugLines.contains { $0.line == 1 || $0.line == 2 })
        XCTAssertLessThan(buffer.visibleDebugLines.first { $0.line == 3 }!.y, before)
        editor.toggleFold(0)
        XCTAssertEqual(buffer.visibleDebugLines.first { $0.line == 3 }!.y, before, accuracy: 0.1)
        XCTAssertTrue(buffer.foldedLines.isEmpty)
        editor.toggleFold(0)
        XCTAssertFalse(editor.textView(editor.text, shouldChangeTextIn: NSRange(location: source.utf16.count / 2, length: 1), replacementString: ""))
        XCTAssertTrue(buffer.foldedLines.isEmpty); XCTAssertEqual(editor.text.string, source)
    }
    @MainActor func testHeadingFoldHidesHostedPreviewsAndRetainsTheirViews() throws {
        let source = """
        # Fold this section

        | A | B |
        | --- | --- |
        | One | Two |

        <h:diagram>
        graph TD; A-->B
        </h:diagram>

        Output anchor

        # Next section

        | Outside | Number |
        | --- | --- |
        | Visible | 1 |
        """
        let sourceLines = source.components(separatedBy: "\n")
        let nextHeading = try XCTUnwrap(sourceLines.firstIndex(of: "# Next section"))
        let outputLine = try XCTUnwrap(sourceLines.firstIndex(of: "Output anchor"))
        let file = FileNode(name: "fold.md", path: "fold.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let editor = MacEditor(buffer)
        editor.scroll.frame = CGRect(x: 0, y: 0, width: 620, height: 1100)
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        buffer.terminalOutputRevision = buffer.sourceEditIdentity
        buffer.terminalOutput[outputLine] = "Recorded result"
        buffer.renderMarkup?()
        let grids = editor.text.subviews.compactMap { $0 as? NSHostingView<NativeTableGrid> }
            .sorted { $0.rootView.table.range.location < $1.rootView.table.range.location }
        XCTAssertEqual(grids.count, 2)
        guard grids.count == 2 else { return }
        let diagram = try XCTUnwrap(editor.text.subviews.first { $0 is NSHostingView<NativeDiagramPreview> })
        let output = try XCTUnwrap(editor.text.subviews.first { $0 is NSHostingView<AnyView> })
        let inside: [NSView] = [grids[0], diagram, output]
        XCTAssertTrue(inside.allSatisfy { !$0.isHidden })
        let before = try XCTUnwrap(buffer.visibleDebugLines.first { $0.line == nextHeading }).y

        editor.toggleFold(0)
        XCTAssertTrue(inside.allSatisfy { $0.isHidden && $0.superview === editor.text })
        let accessible = editor.text.accessibilityChildren() ?? []
        XCTAssertFalse(accessible.contains { ($0 as? NSView) === grids[0] })
        XCTAssertFalse(grids[1].isHidden)
        let folded = try XCTUnwrap(buffer.visibleDebugLines.first { $0.line == nextHeading }).y
        XCTAssertLessThan(folded, before - grids[0].frame.height)
        XCTAssertEqual(editor.text.string, source)
        XCTAssertFalse(buffer.dirty)

        editor.toggleFold(0)
        XCTAssertTrue(inside.allSatisfy { !$0.isHidden && $0.superview === editor.text })
        XCTAssertFalse(grids[1].isHidden)
        XCTAssertEqual(try XCTUnwrap(buffer.visibleDebugLines.first { $0.line == nextHeading }).y, before, accuracy: 0.5)
        XCTAssertEqual(buffer.text, source)
    }
    func testIndentationFoldOffsets() {
        let source = "😀 header\n\tchild\n        nested\n\nnext\n"
        let ranges = simpleFoldRanges(source)
        XCTAssertEqual(ranges.map(\.line), [0, 1])
        XCTAssertEqual(ranges.map { (source as NSString).substring(with: $0.range) }, ["\n\tchild\n        nested", "\n        nested"])
        XCTAssertTrue(simpleFoldRanges("one\ntwo\n").isEmpty)
    }
    @MainActor func testLogicalLineGutterUsesNativeWrappedLayout() {
        let file = FileNode(name: "numbers.txt", path: "numbers.txt", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "", hash: "base"))
        let editor = MacEditor(buffer)
        editor.text.textContainer?.containerSize = NSSize(width: 120, height: CGFloat.greatestFiniteMagnitude)
        for source in ["", "one\ntwo\n", String(repeating: "word ", count: 30) + "\nlast\n"] {
            editor.text.string = source
            editor.measureDebugLines()
            XCTAssertEqual(buffer.visibleDebugLines.map(\.line), Array(0...source.filter { $0 == "\n" }.count))
            XCTAssertTrue(zip(buffer.visibleDebugLines, buffer.visibleDebugLines.dropFirst()).allSatisfy { $0.y < $1.y })
        }
        // Wrapping adds visual height without adding logical numbers.
        XCTAssertGreaterThan(buffer.visibleDebugLines[1].y - buffer.visibleDebugLines[0].y, buffer.visibleDebugLines[0].height * 2)
    }
    #endif
    @MainActor func testAgentAnswerReplacementRetainsTheReadingAndDraft() {
        let session = AgentSession()
        session.prompt = "Unsent response"
        let answer = session.document("turn-agent", "Initial answer")
        answer.selection = NSRange(location: 3, length: 2)
        let updated = session.document("turn-agent", "Initial answer with more detail")
        XCTAssertTrue(updated === answer)
        XCTAssertEqual(updated.selection, NSRange(location: 3, length: 2))
        XCTAssertEqual(updated.text, "Initial answer with more detail")
        XCTAssertEqual(updated.base, updated.text)
        XCTAssertTrue(updated.readOnly)
        XCTAssertFalse(updated.dirty)
        XCTAssertEqual(session.prompt, "Unsent response")
    }
    #if os(macOS)
    @MainActor func testMountedAgentEditorsKeepReadingAndDraftHistory() async throws {
        let session = AgentSession()
        let prompt = "# Recorded question"
        let answer = (1...60).map { "Answer line \($0)\n" }.joined()
        session.turns = [AgentTurn(id: "turn", prompt: prompt, answer: answer, status: "ok")]
        session.select("turn")
        session.prompt = "# Draft"

        let host = NSHostingView(rootView: AgentPane(engine: nil, session: session))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 800, height: 850),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        defer { window.orderOut(nil) }
        func editor(_ path: String, in view: NSView) -> SimpleMacTextView? {
            if let text = view as? SimpleMacTextView, text.accessibilityLabel() == path { return text }
            for child in view.subviews {
                if let found = editor(path, in: child) { return found }
            }
            return nil
        }
        func settle(_ condition: () -> Bool) async throws {
            for _ in 0..<100 {
                host.layoutSubtreeIfNeeded()
                if condition() { return }
                try await Task.sleep(for: .milliseconds(20))
            }
        }
        let userPath = "hick-agent-message:///turn-user.md"
        let answerPath = "hick-agent-message:///turn-agent.md"
        try await settle { editor(userPath, in: host) != nil && editor(answerPath, in: host) != nil }
        let user = try XCTUnwrap(editor(userPath, in: host))
        let reading = try XCTUnwrap(editor(answerPath, in: host))
        let composer = try XCTUnwrap(editor("conversation/draft.md", in: host))
        for recorded in [user, reading] {
            XCTAssertFalse(recorded.isEditable)
            let original = recorded.string
            recorded.insertText("unexpected edit", replacementRange: NSRange(location: 0, length: 0))
            XCTAssertEqual(recorded.string, original)
        }
        XCTAssertTrue(composer.isEditable)
        let submit = try XCTUnwrap(composer.submitMessage)
        var submissions: [String] = []
        composer.submitMessage = { submissions.append(session.prompt); submit() }
        XCTAssertTrue(window.makeFirstResponder(composer))
        composer.setSelectedRange(NSRange(location: 7, length: 0))
        func returnKey(_ modifiers: NSEvent.ModifierFlags = []) throws {
            let event = try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero,
                modifierFlags: modifiers, timestamp: 0, windowNumber: window.windowNumber,
                context: nil, characters: "\r", charactersIgnoringModifiers: "\r", isARepeat: false, keyCode: 36))
            composer.keyDown(with: event)
        }
        try returnKey(.shift)
        XCTAssertEqual(session.prompt, "# Draft\n")
        XCTAssertTrue(submissions.isEmpty)
        try returnKey()
        XCTAssertEqual(submissions, ["# Draft\n"])
        XCTAssertEqual(session.prompt, "# Draft\n")
        XCTAssertTrue(composer.undoManager?.canUndo == true)

        let selection = NSRange(location: 9, length: 4)
        reading.setSelectedRange(selection)
        let scroll = try XCTUnwrap(reading.enclosingScrollView)
        let container = try XCTUnwrap(reading.textContainer)
        reading.layoutManager?.ensureLayout(for: container)
        scroll.contentView.scroll(to: CGPoint(x: 0, y: 120))
        let viewport = scroll.contentView.bounds.origin
        XCTAssertGreaterThan(viewport.y, 0)
        let updated = answer + "One more line.\n"
        session.turns = [AgentTurn(id: "turn", prompt: prompt, answer: updated, status: "ok")]
        try await settle { reading.string == updated }
        XCTAssertEqual(reading.string, updated)
        XCTAssertTrue(editor(answerPath, in: host) === reading)
        XCTAssertEqual(reading.selectedRange(), selection)
        XCTAssertEqual(scroll.contentView.bounds.origin, viewport)
        XCTAssertTrue(editor("conversation/draft.md", in: host) === composer)
        XCTAssertEqual(session.prompt, "# Draft\n")
        composer.undoManager?.undo()
        XCTAssertEqual(session.prompt, "# Draft")
        composer.submitMessage = { submissions.append(session.prompt); submit() }
        composer.setMarkedText("未", selectedRange: NSRange(location: 1, length: 0),
                               replacementRange: NSRange(location: NSNotFound, length: 0))
        XCTAssertTrue(composer.hasMarkedText())
        try returnKey()
        XCTAssertEqual(submissions, ["# Draft\n"])
    }
    #endif
    @MainActor func testAgentHistoryKeepsTheBranchBoundaryAndSidebar() {
        let session = AgentSession()
        session.messageForks = true
        session.turns = [
            AgentTurn(id: "root", prompt: "Original", answer: "Reply", status: "ok"),
            AgentTurn(id: "sibling", prompt: "Original follow-up", status: "ok", parent_id: "root"),
            AgentTurn(id: "fork", prompt: "Fork", status: "ok", parent_id: "root", parent_is_user: true)
        ]
        session.select("fork")
        XCTAssertEqual(session.transcript.map(\.id), ["root", "fork"])
        XCTAssertEqual(session.transcript.map(\.userOnly), [true, false])
        session.select("root", fork: false)
        XCTAssertEqual(session.transcript.map(\.userOnly), [false])
        session.select(nil)
        XCTAssertTrue(session.transcript.isEmpty)
        XCTAssertEqual(PaneLayout.workspaceDefault().nodes["files-group"]?.tabs, ["files", "agent-history"])
        let workspace = Workspace()
        workspace.agent.turns = session.turns
        workspace.agent.messageForks = true
        workspace.openConversation("fork")
        let first = workspace.activeTab!
        let firstSession = workspace.agentSession(first)!
        firstSession.prompt = "Keep this draft"
        workspace.openConversation("fork")
        XCTAssertEqual(workspace.activeTab, first)
        XCTAssertEqual(workspace.conversations.count, 1)
        XCTAssertTrue(formattedNativeToolJSON("{\"value\":9007199254740993123,\"ok\":true}").contains("\n  \"value\": 9007199254740993123"))
        XCTAssertEqual(formattedNativeToolJSON("plain output"), "plain output")
        workspace.openConversation("sibling")
        let second = workspace.activeTab!
        XCTAssertNotEqual(first, second)
        XCTAssertFalse(workspace.agentSession(second) === firstSession)
        XCTAssertEqual(firstSession.prompt, "Keep this draft")
        XCTAssertEqual(firstSession.tip, "fork")
        XCTAssertEqual(workspace.agentSession(second)?.tip, "sibling")
        XCTAssertEqual(workspace.tabIcon(first), "bubble.left")
        XCTAssertEqual(workspace.tabIcon(nativeSourceTab("agent")), "doc.text")
        XCTAssertNil(NativeTabIdentity(address: first).sourcePath)
        workspace.close(first)
        XCTAssertTrue(workspace.layout.groups().contains { $0.tabs.containsTab(first) })
    }

    func testSharedLayoutScenarios() throws {
        let apps = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let data = try Data(contentsOf: apps.appendingPathComponent("simple-contract/layout-cases.json"))
        let fixture = try JSONDecoder().decode(Fixture.self, from: data)
        for point in fixture.edgeCases { XCTAssertEqual(dropEdge(point.x, point.y), point.edge) }
        for scenario in fixture.cases {
            var layout = PaneLayout()
            for step in scenario.steps {
                let group = step.target ?? step.group.map { layout.groups()[$0].id } ?? ""
                switch step.op {
                case "open": layout.activate(step.tab!, in: group)
                case "move": layout.move(step.tab!, to: group, before: step.before)
                case "dock": layout.dock(step.tab!, to: group, edge: step.edge!, newID: step.id!)
                case "affinity": layout.openAdjacent(step.tab!, to: group, edge: step.edge!, newID: step.id!)
                case "remove": layout.remove(step.tab!)
                case "split": _ = layout.split(group, axis: step.axis!, newID: step.id!)
                default: XCTFail("Unknown shared operation: \(step.op)")
                }
            }
            XCTAssertEqual(layout.groups().map(\.tabs), scenario.expected, scenario.name)
            func axes(_ id: String) -> [String] {
                guard let node = layout.nodes[id], let axis = node.axis else { return [] }
                return [axis] + axes(node.first!) + axes(node.second!)
            }
            if let expected = scenario.axes { XCTAssertEqual(axes(layout.rootID), expected, scenario.name) }
            for group in layout.groups() { XCTAssertTrue(group.active == nil || group.tabs.contains(group.active!), scenario.name) }
        }
    }
    func testNativeSemanticRangesUseUTF16AndRejectCrossLineTokens() {
        let tokens = decodeNativeTokens([0, 3, 3, 0, 0, 1, 0, 6, 1, 0], legend: ["keyword", "variable"], source: "😀 let\nlength")
        XCTAssertEqual(tokens.map(\.range), [NSRange(location: 3, length: 3), NSRange(location: 7, length: 6)])
        XCTAssertEqual(tokens.map(\.kind), ["keyword", "variable"])
        XCTAssertTrue(decodeNativeTokens([0, 3, 20, 0, 0], legend: ["keyword"], source: "😀 let").isEmpty)
        XCTAssertEqual(languageURI("a space/100%#?.md"), "hick:///a%20space/100%25%23%3F.md")
    }
    @MainActor func testNativeCompletionRejectsChangedSourceOrSelection() async throws {
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: "a.py", content: "cou", hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        var edits = 0
        buffer.applyLanguageCompletion = { _, _, _, _ in edits += 1; return true }
        let item = NativeCompletion(id: 1, label: "counter", detail: "", range: NSRange(location: 0, length: 3), insert: "counter", source: "cou", selection: NSRange(location: 3, length: 0))
        buffer.selection = NSRange(location: 2, length: 0); await service.accept(item); XCTAssertEqual(edits, 0)
        buffer.selection = item.selection; buffer.text = "changed"; await service.accept(item); XCTAssertEqual(edits, 0)
        buffer.text = item.source; await service.accept(item); XCTAssertEqual(edits, 1)
    }
    @MainActor func testRealNativeLanguageChannel() async throws {
        guard let origin = ProcessInfo.processInfo.environment["HICKORY_NATIVE_LSP_ORIGIN"] else { throw XCTSkip("Set HICKORY_NATIVE_LSP_ORIGIN for the focused real-server witness") }
        let file = FileNode(name: "native-language-check.py", path: "native-language-check.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "counter = 1\nprint(counter)\n", hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: origin), buffer: buffer); buffer.language = service
        service.start(); defer { service.close() }
        for _ in 0..<100 { if !service.tokens.isEmpty { break }; try await Task.sleep(for: .milliseconds(100)) }
        XCTAssertFalse(service.tokens.isEmpty, service.status)
        buffer.selection = NSRange(location: 2, length: 0); await service.inspect()
        XCTAssertFalse(service.hover.isEmpty, "The real Python hover should describe counter")
        buffer.text = "counter = 1\ncou"; buffer.selection = NSRange(location: buffer.text.utf16.count, length: 0)
        await service.complete()
        XCTAssertTrue(service.suggestions.contains { $0.label == "counter" }, service.status)
    }
    @MainActor func testRealNativeLiterateLanguageChannel() async throws {
        guard let origin = ProcessInfo.processInfo.environment["HICKORY_NATIVE_LSP_ORIGIN"] else { throw XCTSkip("Set HICKORY_NATIVE_LSP_ORIGIN for the focused real-server witness") }
        let engine = try Engine(address: origin)
        let connection = NativeLanguageConnection(engine: engine)
        defer { connection.close() }
        let plainFile = FileNode(name: "native-late-tab-first.py", path: "native-late-tab-first.py", dir: false)
        let plainBuffer = DocumentBuffer(file: plainFile, text: FileText(path: plainFile.path, content: "counter = 1\nprint(counter)\n", hash: "base"))
        let plainLanguage = NativeLanguage(engine: engine, buffer: plainBuffer, connection: connection)
        plainBuffer.language = plainLanguage
        plainLanguage.start()
        defer { plainLanguage.close() }
        for _ in 0..<100 { if !plainLanguage.tokens.isEmpty { break }; try await Task.sleep(for: .milliseconds(100)) }
        XCTAssertFalse(plainLanguage.tokens.isEmpty, plainLanguage.status)
        let file = FileNode(name: "native-literate-check.md", path: "native-literate-check.md", dir: false)
        let source = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"probe.py\" language=\"python\">\ncounter = 1\nprint(counter)\n</h:file>\n</h:doc>\n"
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: engine, buffer: buffer, connection: connection); buffer.language = service
        service.start(); defer { service.close() }
        for _ in 0..<100 { if !service.tokens.isEmpty { break }; try await Task.sleep(for: .milliseconds(100)) }
        XCTAssertTrue(service.tokens.contains { (source as NSString).substring(with: $0.range) == "counter" }, service.status)
        let expression = (source as NSString).range(of: "print(counter)")
        buffer.selection = NSRange(location: expression.location + "print(counter".utf16.count, length: 0)
        await service.complete(); XCTAssertTrue(service.suggestions.contains { $0.label == "counter" }, service.status)
    }
    func testInvalidMoveRetainsTab() {
        var layout = PaneLayout(); layout.activate("notes.md", in: "document-group")
        layout.move("notes.md", to: "missing")
        XCTAssertEqual(layout.nodes["document-group"]?.tabs, ["notes.md"])
    }
    func testStableResizeDrag() {
        func split(_ displacement: Double) -> Double {
            StableResizeDrag.target(start: 0.5, translation: displacement, scale: 1 / 400, limits: 0.1...0.9)
        }
        XCTAssertEqual(split(40), 0.6, accuracy: 0.0001)
        XCTAssertEqual(split(60), 0.65, accuracy: 0.0001)
        XCTAssertEqual(split(400), 0.9)
        XCTAssertEqual(split(40), 0.6, accuracy: 0.0001)
        XCTAssertEqual(split(-40), 0.4, accuracy: 0.0001)
        func gutter(_ displacement: Double) -> Double {
            StableResizeDrag.target(start: 100, translation: displacement, scale: -1, limits: 24...220)
        }
        XCTAssertEqual(gutter(-40), 140)
        XCTAssertEqual(gutter(-300), 220)
        XCTAssertEqual(gutter(-40), 140)
        XCTAssertEqual(gutter(300), 24)
        XCTAssertEqual(gutter(0), 100)
    }
    func testResizeBounds() {
        var layout = PaneLayout(); layout.resize("root", ratio: 10); XCTAssertEqual(layout.nodes["root"]?.ratio, 0.9)
        layout.resize("root", ratio: -10); XCTAssertEqual(layout.nodes["root"]?.ratio, 0.1)
    }
}
</ui:copy>

## Measure the mounted Apple editor on the Blazor README

Open the real fixture in the native editor, attach its parsed markup, and
measure viewport refreshes while preserving the text and selection. Request
one or more fixture copy counts with `HICKORY_EDITOR_BENCH_REPETITIONS`.

<ui:copy id="apple-blazor-native-viewport-workload">

#if os(macOS)
extension ParityTests {
    @MainActor func testNativeViewportCountsCRLFRowsBeforeMarkupArrives() {
        let source = "first\r\nsecond\r\nthird\r\n"
        let file = FileNode(name: "notes.md", path: "notes.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let editor = MacEditor(buffer)
        XCTAssertFalse(exactUTF8(buffer.inlineMarkup.source, source))
        editor.measureDebugLines(refreshInlineGeometry: false)
        XCTAssertEqual(buffer.visibleDebugLines.map(\.line), [0, 1, 2, 3])
        XCTAssertEqual(editor.text.string, source)
    }

    @MainActor func testBlazorNativeEditorViewportWorkload() throws {
        // Contract: .hickory-source/frontends/contract.md
        guard let requested = ProcessInfo.processInfo.environment["HICKORY_EDITOR_BENCH_REPETITIONS"] else {
            throw XCTSkip("Set HICKORY_EDITOR_BENCH_REPETITIONS to exercise the large editor workload.")
        }
        let root = (0..<4).reduce(URL(fileURLWithPath: #filePath)) { url, _ in url.deletingLastPathComponent() }
        let demo = try String(contentsOf: root.appendingPathComponent("examples/projects/blazor-todos/README.md"), encoding: .utf8)
        let clock = ContinuousClock()
        func ms(_ duration: Duration) -> Double {
            let parts = duration.components
            return Double(parts.seconds) * 1000 + Double(parts.attoseconds) / 1e15
        }
        _ = NSApplication.shared
        for copies in requested.split(separator: ",").compactMap({ Int($0) }).filter({ $0 > 0 }) {
            let source = String(repeating: demo, count: copies)
            let file = FileNode(name: "README.md", path: "README.md", dir: false)
            let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
            let parseStart = clock.now
            let markup = computeInlineMarkup(source, path: file.path)
            let parse = parseStart.duration(to: clock.now)
            let openStart = clock.now
            let editor = MacEditor(buffer)
            let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
            window.contentView = editor.scroll
            window.orderFront(nil)
            defer { window.orderOut(nil); window.contentView = nil }
            editor.scroll.displayIfNeeded()
            let opened = openStart.duration(to: clock.now)

            let attachStart = clock.now
            buffer.inlineMarkup = markup
            buffer.renderMarkup?()
            let attached = attachStart.duration(to: clock.now)
            let sourceText = source as NSString
            let selection = NSRange(location: min(3, sourceText.length), length: 0)
            editor.text.setSelectedRange(selection)
            var refreshes: [Double] = [], viewportMeasures: [Double] = []
            for scrollY in [120.0, 240.0, 360.0, 480.0, 600.0, 720.0, 840.0, 960.0] {
                editor.scroll.contentView.scroll(to: NSPoint(x: 0, y: scrollY))
                let before = editor.scroll.contentView.bounds.origin.y
                let start = clock.now
                editor.measureDebugLines()
                refreshes.append(ms(start.duration(to: clock.now)))
                let viewportStart = clock.now
                editor.measureDebugLines(refreshInlineGeometry: false)
                viewportMeasures.append(ms(viewportStart.duration(to: clock.now)))
                XCTAssertEqual(editor.scroll.contentView.bounds.origin.y, before, accuracy: 1)
                XCTAssertEqual(editor.text.selectedRange(), selection)
                XCTAssertFalse(buffer.visibleDebugLines.isEmpty)
            }
            XCTAssertEqual(editor.text.string, source)
            print("Editor viewport \(source.utf8.count) bytes: open \(ms(opened)) ms, parse \(ms(parse)) ms, attach \(ms(attached)) ms, refresh max \(refreshes.max() ?? 0) ms, viewport only max \(viewportMeasures.max() ?? 0) ms")
        }
    }
}
#endif
</ui:copy>

## Exercise a workspace tab through the mounted Rust editor

Start with a visibly mounted read-only preview, then grant normal workspace
authority. The test sends AppKit input, uses the source Undo and Redo commands,
and verifies the exact text and physical guard submitted by the ordinary Save
action. A model revision arriving before SwiftUI refreshes must refuse old
edits. The mounted surface then adopts that revision in place.

The math witness places two formulas after a surrogate pair and clicks the
punctuation after both. Check the authored offset after Core Text compacts the
display, then move the caret into one formula and retain the other preview.
An isolated prose line also needs to wrap around its equation. Resize it
between a single visual row and several, then edit on a continuation and
compare the exact CRLF source.

When typing at the start of an authored continuation, check its geometry
before the workspace's background parse can complete. An ordinary letter keeps
the continuation joined. A possible heading marker restores its own row while
the new parse is pending.

For containers, measure the first word on an authored quote continuation.
Its caret should follow the preceding word by exactly one space. Check that
each list item, blank quote separator, explicit break and setext underline
still has its own row. Editing the continuation must use its authored offset.

The opt-in workload opens both the Blazor demo and a document with repeated
CRLF sections containing rich content. Time readable rows independently of
the first mounted table. For the largest fixture, the first table must appear
while the full scan is still pending. Jump to the last table to check that the earlier
grid leaves the viewport and the new grid attaches without changing the
source selection. The wall-clock results include SwiftUI, AppKit and the
workspace buffer on the machine running the benchmark.
Time the native input callback and the following paint separately for the
first marked text and for an updated candidate. Read each candidate through
AppKit and verify that the shared Rust revision stays unchanged.
For a marked workspace fixture, report save time after the buffer adopts the
new guard and both disk and an independent session confirm the edited bytes.

The automatic routing witness opens an extensionless source larger than 8 MiB
without setting a runtime override. It crosses the same selection boundary as
a large log or code file. Check that a distant edit stays in the Rust draft
and Undo returns to the exact saved bytes in the same mounted view.
Then replace the saved baseline at the same length. Its previous retained
snapshot must stop deciding whether the buffer is dirty.

The post-edit witness shifts an opening table with two consecutive edits.
The bounded preview must return at the latest UTF-16 offset while full
indexing is still in flight. Check the same editor, caret and viewport.
After exact indexing, prose caret moves should reuse the installed
presentation even with thousands of offscreen equations. Moving into a table
must still expose source, and returning to prose must restore the grid.

The Find witness puts a marker across a search window boundary and repeats it
at the end of the expanded Blazor fixture. Reopen the retained draft, select
and replace the matches, and check that neither revision gained a full Swift
string. Reusing the original match after replacement must fail.

<ui:copy id="apple-rust-workspace-witness">
#if os(macOS) && canImport(HickoryRustEditor)
import HickoryRustEditor

private final class RustWorkspaceSaveProtocol: URLProtocol {
    static var requests = 0
    static var expected = ""
    override class func canInit(with request: URLRequest) -> Bool { true }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func startLoading() {
        Self.requests += 1
        do {
            var data = request.httpBody ?? Data()
            if let stream = request.httpBodyStream, data.isEmpty {
                stream.open(); defer { stream.close() }
                var bytes = [UInt8](repeating: 0, count: 4096)
                while stream.hasBytesAvailable {
                    let size = stream.read(&bytes, maxLength: bytes.count)
                    guard size > 0 else { break }
                    data.append(contentsOf: bytes.prefix(size))
                }
            }
            guard let url = request.url, request.httpMethod == "PUT", url.path == "/api/source-history/file",
                  let body = try JSONSerialization.jsonObject(with: data) as? [String: Any],
                  body["path"] as? String == "README.md", body["save_guard"] as? String == "original-guard",
                  body["base_hash"] as? String == "original-hash", let requestID = body["request_id"] as? String,
                  let source = body["content"] as? String, exactUTF8(source, Self.expected) else {
                throw URLError(.badServerResponse)
            }
            let receipt = try JSONSerialization.data(withJSONObject: [
                "version": 1, "history_protocol": 1, "path": "README.md", "request_id": requestID,
                "source_hash": nativeSourceHash(source), "save_guard": "saved-guard", "hash": "saved-hash",
                "history": ["available": true, "outcome": "published"],
            ])
            let response = HTTPURLResponse(url: url, statusCode: 200, httpVersion: nil, headerFields: ["Content-Type": "application/json"])!
            client?.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
            client?.urlProtocol(self, didLoad: receipt)
            client?.urlProtocolDidFinishLoading(self)
        } catch { client?.urlProtocol(self, didFailWithError: error) }
    }
    override func stopLoading() {}
}

extension ParityTests {
    @MainActor func testMountedRustWorkspaceWrapsFencedCodeAtAnIndentedSeparator() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let code = "    call(firstArgumentName, secondArgumentName, thirdArgumentName, fourthArgumentName)"
        let source = "~~~rust\n" + code + "\n~~~\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 430, height: 270),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        editor.wrapsSourceLines = true
        let markup = computeInlineMarkup(source, path: file.path)
        XCTAssertEqual(Array(markup.codeLines), [1])
        buffer.inlineMarkup = markup
        buffer.renderMarkup?()
        let rowHeight = try XCTUnwrap(editor.visibleSourceRows().first?.height)
        let codeStart = (source as NSString).range(of: code).location
        func click(_ x: CGFloat, y: CGFloat) throws -> Int {
            let event = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
                location: editor.convert(CGPoint(x: x, y: y), to: nil), modifierFlags: [], timestamp: 0,
                windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
            editor.mouseDown(with: event)
            return editor.sourceSelection.location
        }
        var continuation: Int?
        for _ in 0..<40 {
            if let row = editor.visibleSourceRows().first(where: { $0.line == 1 }), row.height >= rowHeight * 2 {
                let y = row.y + rowHeight * 1.5
                let edge = try click(5, y: y)
                let indent = try click(16, y: y)
                if indent == edge, edge > codeStart, edge < codeStart + code.utf16.count {
                    continuation = edge
                    break
                }
            }
            try await Task.sleep(for: .milliseconds(25))
        }
        let offset = try XCTUnwrap(continuation)
        XCTAssertTrue((source as NSString).substring(to: offset).hasSuffix(", "))
        editor.insertText("X")
        let edited = (source as NSString).replacingCharacters(in: NSRange(location: offset, length: 0), with: "X")
        XCTAssertTrue(exactUTF8(buffer.text, edited))

        // A deep continuation in the same authored line must still have the
        // fenced language's break positions and the first row's indentation.
        let statement = "render(entry.withTitle(\"quoted, .value\"), next); "
        let lead = "~~~rust\n    "
        let repeated = String(repeating: statement, count: 4_096)
        let long = lead + repeated + "next();\n~~~\n"
        buffer.text = long
        let deadline = ContinuousClock.now + .seconds(8)
        while (!editor.document.snapshot().matchesText(long) || !exactUTF8(buffer.inlineMarkup.source, long)),
              ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(Array(buffer.inlineMarkup.codeLines), [1])
        let deep = lead.utf16.count + repeated.utf16.count - 2 * statement.utf16.count
        let caret = NSRange(location: deep, length: 0)
        XCTAssertTrue(editor.setSelection(caret))
        func placement() -> NSRect {
            let screen = editor.firstRect(forCharacterRange: caret, actualRange: nil)
            return screen.isEmpty ? .zero : editor.convert(window.convertFromScreen(screen), from: nil)
        }
        let reflowDeadline = ContinuousClock.now + .seconds(8)
        var local = placement()
        while (editor.visibleRect.minY <= 1_000 || local.isEmpty || !editor.visibleRect.contains(local)),
              ContinuousClock.now < reflowDeadline {
            try await Task.sleep(for: .milliseconds(25))
            local = placement()
        }
        XCTAssertGreaterThan(editor.visibleRect.minY, 1_000)
        XCTAssertTrue(editor.visibleRect.contains(local), "Deep code caret \(local) falls outside \(editor.visibleRect)")
        let edge = try click(5, y: local.midY)
        let indent = try click(16, y: local.midY)
        XCTAssertEqual(edge, indent)
        XCTAssertGreaterThan(edge, 131_072)
        let preceding = (long as NSString).substring(to: edge)
        XCTAssertTrue(preceding.hasSuffix(", ") || preceding.hasSuffix("; ") || (long as NSString).substring(from: edge).hasPrefix("."))
        XCTAssertTrue(exactUTF8(buffer.text, long))
    }

    @MainActor func testMountedRustWorkspaceOpensHiddenAgentInstructions() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let source = "Agent instructions\n\n@.instructions/just.md\n"
        let destination = ".instructions/just.md"
        let workspace = Workspace()
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [ResponseProtocol.self]
        let session = URLSession(configuration: configuration)
        let engine = try Engine(address: "http://127.0.0.1:1", session: session)
        workspace.engine = engine
        let responses = ResponseProtocol.responsesByPath
        let status = ResponseProtocol.status
        defer {
            session.invalidateAndCancel()
            ResponseProtocol.responsesByPath = responses
            ResponseProtocol.status = status
        }
        ResponseProtocol.status = 200
        ResponseProtocol.responsesByPath = [
            "/api/files/entry": try JSONSerialization.data(withJSONObject: [
                "name": "just.md", "path": destination, "dir": false, "doc_id": "instruction",
            ]),
            "/api/docs/instruction": try JSONSerialization.data(withJSONObject: [
                "path": destination, "source": "# Local instructions\n",
            ]),
        ]
        let file = FileNode(name: "AGENTS.md", path: "AGENTS.md", dir: false)
        workspace.rootFiles = [file]
        let buffer = workspace.retainBuffer(file, text: FileText(path: file.path, content: source, hash: "fixture"), engine: engine)
        defer { workspace.buffers.values.forEach { $0.language?.close() } }
        await workspace.open(file)
        buffer.inlineMarkup = computeInlineMarkup(source, path: file.path)
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 480, height: 420),
            styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let at = (source as NSString).range(of: ".instructions").location
        _ = editor.setSelection(NSRange(location: at, length: 0))
        let event = try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero,
            modifierFlags: [.command, .shift], timestamp: 0, windowNumber: window.windowNumber,
            context: nil, characters: "\r", charactersIgnoringModifiers: "\r", isARepeat: false, keyCode: 36))
        editor.keyDown(with: event)
        let deadline = ContinuousClock.now + .seconds(5)
        while workspace.currentBuffer?.file.path != destination, ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(20))
        }
        XCTAssertEqual(workspace.currentBuffer?.file.path, destination)
        XCTAssertEqual(workspace.currentBuffer?.text, "# Local instructions\n")
        XCTAssertNil(workspace.workspaceFile(destination))

        await workspace.open(file)
        let rect = editor.firstRect(forCharacterRange: NSRange(location: at, length: 1), actualRange: nil)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: CGPoint(x: rect.midX, y: rect.midY)),
            modifierFlags: [.command], timestamp: 0, windowNumber: window.windowNumber,
            context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        let pointerDeadline = ContinuousClock.now + .seconds(5)
        while workspace.currentBuffer?.file.path != destination, ContinuousClock.now < pointerDeadline {
            try await Task.sleep(for: .milliseconds(20))
        }
        XCTAssertEqual(workspace.currentBuffer?.file.path, destination)
        XCTAssertEqual(buffer.text, source)
    }

    @MainActor func testMountedRustWorkspaceWrapsAcrossAuthoredProseLines() async throws {
        guard RustWorkspaceEditor.isEnabled, rustParagraphWrappingEnabled else {
            throw XCTSkip("Enable the macOS Rust paragraph wrapper.")
        }
        _ = NSApplication.shared
        let source = "Amber blue\r\nGreen orange violet\r\n\r\nHard break  \r\nStill separate\r\n\r\n```swift\r\nlet x = 1\r\nlet y = 2\r\n```\r\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 480, height: 420),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let deadline = ContinuousClock.now + .seconds(5)
        while editor.visibleSourceRows().contains(where: { $0.line == 1 }), ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        let lines = editor.visibleSourceRows().map(\.line)
        XCTAssertEqual(Array(lines.prefix(5)), [0, 2, 3, 4, 5])
        XCTAssertTrue(lines.contains(7) && lines.contains(8))
        let green = (source as NSString).range(of: "Green").location
        let first = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
        let second = editor.firstRect(forCharacterRange: NSRange(location: green, length: 0), actualRange: nil)
        XCTAssertEqual(first.minY, second.minY, accuracy: 0.5)
        XCTAssertGreaterThan(second.minX, first.minX + 30)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: CGPoint(x: second.minX + 1, y: second.midY)),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil, eventNumber: 0,
            clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: green, length: 0))
        editor.moveToBeginningOfLine(nil)
        XCTAssertEqual(editor.sourceSelection.location, 0)
        editor.mouseDown(with: click)
        editor.insertText("X")
        let edited = (source as NSString).replacingCharacters(in: NSRange(location: green, length: 0), with: "X")
        XCTAssertTrue(exactUTF8(buffer.text, edited))
        let continued = editor.firstRect(forCharacterRange: NSRange(location: green, length: 0), actualRange: nil)
        XCTAssertFalse(continued.isEmpty)
        XCTAssertEqual(continued.minY, first.minY, accuracy: 0.5)
        XCTAssertGreaterThan(continued.minX, first.minX + 30)
        XCTAssertFalse(editor.visibleSourceRows().contains { $0.line == 1 })
        XCTAssertTrue(editor.setSelection(NSRange(location: green, length: 0)))
        editor.insertText("# ")
        let heading = (edited as NSString).replacingCharacters(in: NSRange(location: green, length: 0), with: "# ")
        XCTAssertTrue(exactUTF8(buffer.text, heading))
        XCTAssertTrue(editor.visibleSourceRows().contains { $0.line == 1 })
        let headingDeadline = ContinuousClock.now + .seconds(5)
        while !exactUTF8(buffer.inlineMarkup.source, heading), ContinuousClock.now < headingDeadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertTrue(exactUTF8(buffer.inlineMarkup.source, heading))
        XCTAssertFalse(buffer.inlineMarkup.proseParagraphs.contains { $0.contains(1) })
    }

    @MainActor func testMountedRustWorkspaceReflowsMarkdownContainers() async throws {
        guard RustWorkspaceEditor.isEnabled, rustParagraphWrappingEnabled else {
            throw XCTSkip("Enable the macOS Rust paragraph wrapper.")
        }
        _ = NSApplication.shared
        let rows = [
            "- List start", "  List continuation", "- Sibling",
            "  - Nested start", "    Nested continuation", "",
            "> Quote start", "> Quote continuation", ">", "> > Inner start", "> > Inner continuation", "",
            "> 1. [x] Task start", ">    Task continuation", "> 2. Hard break  ", ">    Separate line", "",
            "Heading start", "Heading continuation", "===", ""
        ]
        let source = rows.joined(separator: "\r\n")
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 500, height: 640),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let deadline = ContinuousClock.now + .seconds(5)
        while editor.visibleSourceRows().contains(where: { $0.line == 13 }), ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(25))
        }

        let expected = [0, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 16, 17, 19, 20]
        XCTAssertEqual(editor.visibleSourceRows().map(\.line), expected)
        let original = source as NSString
        func caret(_ offset: Int) -> NSRect {
            editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        }
        let prior = NSMaxRange(original.range(of: "Quote start"))
        let continuation = original.range(of: "Quote continuation").location
        XCTAssertEqual(caret(prior).minY, caret(continuation).minY, accuracy: 0.5)
        XCTAssertEqual(caret(continuation).minX - caret(prior).minX,
                       caret(prior).minX - caret(prior - 1).minX, accuracy: 1)
        XCTAssertTrue(exactUTF8(buffer.text, source))

        XCTAssertTrue(editor.setSelection(NSRange(location: continuation, length: 0)))
        editor.insertText("X")
        XCTAssertTrue(exactUTF8(buffer.text, original.replacingCharacters(
            in: NSRange(location: continuation, length: 0), with: "X")))
        XCTAssertEqual(caret(prior).minY, caret(continuation).minY, accuracy: 0.5)
        XCTAssertEqual(buffer.selection.location, continuation + 1)
    }

    @MainActor func testMountedRustWorkspaceWrapsAndEditsContinuation() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let prose = String(repeating: "amber blue green orange violet ", count: 9).trimmingCharacters(in: .whitespaces)
        let source = prose + "\r\n" + String(repeating: "short row\r\n", count: 180)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 430, height: 270),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        editor.wrapsSourceLines = false
        let ordinary = try XCTUnwrap(editor.visibleSourceRows().first)
        editor.wrapsSourceLines = true
        let wrapped = try XCTUnwrap(editor.visibleSourceRows().first)
        XCTAssertEqual(wrapped.line, 0)
        XCTAssertGreaterThan(wrapped.height, ordinary.height * 2)
        XCTAssertEqual(editor.visibleSourceRows().filter { $0.line == 0 }.count, 1)
        XCTAssertTrue(exactUTF8(buffer.text, source))

        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: editor.convert(CGPoint(x: 5, y: ordinary.height * 1.5), to: nil), modifierFlags: [], timestamp: 0,
            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        let position = editor.sourceSelection.location
        XCTAssertGreaterThan(position, 0)
        XCTAssertLessThan(position, prose.utf16.count)
        editor.setCaret(0)
        editor.moveDownAndModifySelection(nil)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: 0, length: position))
        editor.moveUpAndModifySelection(nil)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: 0, length: 0))
        editor.moveDown(nil)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: position, length: 0))
        editor.insertText("!")
        let edited = (source as NSString).replacingCharacters(in: NSRange(location: position, length: 0), with: "!")
        XCTAssertTrue(exactUTF8(buffer.text, edited))
        XCTAssertEqual(buffer.selection.location, position + 1)

        XCTAssertTrue(editor.scroll(toLine: 100))
        let firstVisible = try XCTUnwrap(editor.visibleSourceRows().first?.line)
        XCTAssertGreaterThan(firstVisible, 70)
        window.setContentSize(NSSize(width: 380, height: 270))
        host.layoutSubtreeIfNeeded()
        try await Task.sleep(for: .milliseconds(30))
        XCTAssertEqual(editor.visibleSourceRows().first?.line, firstVisible)
        XCTAssertTrue(editor.scroll(toLine: 0))
        XCTAssertGreaterThan(try XCTUnwrap(editor.visibleSourceRows().first).height, ordinary.height * 2)
    }

    @MainActor func testMountedRustWorkspaceWrapsParagraphAroundInlineMath() async throws {
        guard RustWorkspaceEditor.isEnabled, rustParagraphWrappingEnabled,
              ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else {
            throw XCTSkip("Enable the macOS Rust paragraph wrapper and WebKit witnesses.")
        }
        _ = NSApplication.shared
        let source = "First row\r\nSecond $\\frac{1234567890123456789012345678901234567890}{2}$ then tail\r\n\r\nOutside."
            + String(repeating: "\r\nSeparate row", count: 100)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 520, height: 340),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let equation = try XCTUnwrap(computeInlineMarkup(source, path: file.path).equations.first)
        func widget() -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-inline-equation:\(equation.id)" && $0.alphaValue == 1 }
        }
        for _ in 0..<160 {
            if widget() != nil { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        let measured = try XCTUnwrap(widget()).frame
        let originalWidth = CGFloat(equation.renderedRange.length) * ("M" as NSString).size(withAttributes: [.font: NSFont.monospacedSystemFont(ofSize: 13, weight: .regular)]).width
        XCTAssertLessThan(measured.width, originalWidth)
        XCTAssertEqual(Array(editor.visibleSourceRows().prefix(3).map(\.line)), [0, 2, 3])

        XCTAssertTrue(editor.scroll(toLine: 70))
        XCTAssertNil(widget())
        XCTAssertTrue(editor.scroll(toLine: 0))
        XCTAssertEqual(widget()?.frame, measured)
        let after = NSMaxRange(equation.renderedRange)
        let text = editor.firstRect(forCharacterRange: NSRange(location: after, length: 0), actualRange: nil)
        let first = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
        XCTAssertEqual(text.minY, first.minY, accuracy: 0.5)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: CGPoint(x: text.minX + 1, y: text.midY)),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        XCTAssertEqual(editor.sourceSelection.location, after)
        editor.setCaret(equation.renderedRange.location + 1)
        XCTAssertNil(widget())
        XCTAssertTrue(exactUTF8(buffer.text, source))
        editor.insertText("X")
        let edited = (source as NSString).replacingCharacters(in: NSRange(location: equation.renderedRange.location + 1, length: 0), with: "X")
        XCTAssertTrue(exactUTF8(buffer.text, edited))
    }

    @MainActor func testMountedRustWorkspaceWrapsIsolatedInlineMathLine() async throws {
        guard RustWorkspaceEditor.isEnabled,
              ProcessInfo.processInfo.environment["HICKORY_RUST_WRAP"] == "1",
              ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else {
            throw XCTSkip("Enable the macOS Rust authored-line wrapper and WebKit witnesses.")
        }
        _ = NSApplication.shared
        let source = "Amber blue $\\frac{123456789}{2}$ green orange violet then exact tail.\r\n\r\nOutside.\r\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 720, height: 340),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()

        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let equation = try XCTUnwrap(computeInlineMarkup(source, path: file.path).equations.first)
        func widget(_ id: Int) -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-inline-equation:\(id)" && $0.alphaValue == 1 }
        }
        let deadline = ContinuousClock.now + .seconds(5)
        while widget(equation.id) == nil, ContinuousClock.now < deadline { try await Task.sleep(for: .milliseconds(25)) }
        _ = try XCTUnwrap(widget(equation.id))
        let ordinary = try XCTUnwrap(editor.visibleSourceRows().first)
        let tail = (source as NSString).range(of: "tail").location
        func caretRect(_ offset: Int) -> NSRect {
            editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        }
        XCTAssertEqual(caretRect(0).minY, caretRect(tail).minY, accuracy: 0.5)

        window.setContentSize(NSSize(width: 400, height: 340))
        host.layoutSubtreeIfNeeded()
        try await Task.sleep(for: .milliseconds(30))
        let wrapped = try XCTUnwrap(editor.visibleSourceRows().first)
        XCTAssertGreaterThan(wrapped.height, ordinary.height)
        XCTAssertEqual(editor.visibleSourceRows().filter { $0.line == 0 }.count, 1)
        XCTAssertNotNil(widget(equation.id))
        let hit = caretRect(tail)
        XCTAssertGreaterThan(abs(hit.minY - caretRect(0).minY), 1)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: CGPoint(x: hit.minX + 1, y: hit.midY)),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        XCTAssertEqual(editor.sourceSelection.location, tail)

        editor.insertText("X")
        let edited = (source as NSString).replacingCharacters(in: NSRange(location: tail, length: 0), with: "X")
        XCTAssertTrue(exactUTF8(buffer.text, edited))

        window.setContentSize(NSSize(width: 720, height: 340))
        host.layoutSubtreeIfNeeded()
        try await Task.sleep(for: .milliseconds(30))
        XCTAssertEqual(try XCTUnwrap(editor.visibleSourceRows().first).height, ordinary.height)
        XCTAssertEqual(editor.sourceSelection.location, tail + 1)

        // Start reading deep in a long line while the app is still preparing
        // Markdown. Attaching the typeset equation must keep that caret visible.
        let prefix = String(repeating: "Amber green violet and blue. ", count: 9_600)
        let long = prefix + source
        buffer.text = long
        let mountDeadline = ContinuousClock.now + .seconds(5)
        while !editor.document.snapshot().matchesText(long), ContinuousClock.now < mountDeadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        let longTail = prefix.utf16.count + tail
        XCTAssertTrue(editor.setSelection(NSRange(location: longTail, length: 0)))
        let longEquation = try XCTUnwrap(computeInlineMarkup(long, path: file.path).equations.first)
        let equationDeadline = ContinuousClock.now + .seconds(8)
        while (widget(longEquation.id) == nil || editor.visibleRect.minY <= 1_000),
              ContinuousClock.now < equationDeadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        _ = try XCTUnwrap(widget(longEquation.id))
        let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
        XCTAssertGreaterThan(editor.visibleRect.minY, 1_000)
        XCTAssertTrue(viewport.contains(caretRect(longTail)))
        XCTAssertEqual(editor.sourceSelection.location, longTail)
        editor.setCaret(longEquation.renderedRange.location + 1)
        XCTAssertNil(widget(longEquation.id))
        XCTAssertTrue(exactUTF8(buffer.text, long))
    }

    @MainActor func testMountedRustWorkspaceFlowsInlineMathThroughProse() async throws {
        guard RustWorkspaceEditor.isEnabled, ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else {
            throw XCTSkip("Enable the macOS Rust workspace path and WebKit witnesses.")
        }
        _ = NSApplication.shared
        let source = "🐝 pre $\\frac{123456789}{2}$, then $q^2$; tail\nNext row.\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        let equations = computeInlineMarkup(source, path: file.path).equations
        XCTAssertEqual(equations.count, 2)
        let first = try XCTUnwrap(equations.first), second = try XCTUnwrap(equations.last)
        func widget(_ equation: InlineEquation) -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-inline-equation:\(equation.id)" && $0.alphaValue == 1 }
        }
        func webView(_ view: NSView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { webView($0) }.first
        }
        for _ in 0..<160 {
            if widget(first) != nil && widget(second) != nil { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        let a = try XCTUnwrap(widget(first)), b = try XCTUnwrap(widget(second))
        let rendered = try await XCTUnwrap(webView(a)).evaluateJavaScript("Boolean(document.body.classList.contains('inline-math') && document.querySelector('.katex'))")
        XCTAssertEqual(rendered as? Bool, true)
        XCTAssertEqual(a.frame.minY, b.frame.minY, accuracy: 1)
        XCTAssertGreaterThan(b.frame.minX, a.frame.maxX)
        let sourceWidth = CGFloat(first.renderedRange.length) * ("M" as NSString).size(withAttributes: [.font: NSFont.monospacedSystemFont(ofSize: 13, weight: .regular)]).width
        XCTAssertLessThan(a.frame.width, sourceWidth, "Following prose should use measured math width")
        let framesBeforeMark = [a.frame, b.frame]
        editor.setCaret(first.renderedRange.location)
        editor.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0),
                             replacementRange: NSRange(location: NSNotFound, length: 0))
        XCTAssertTrue(widget(first) === a && widget(second) === b)
        XCTAssertGreaterThan(a.frame.minX, framesBeforeMark[0].minX)
        XCTAssertGreaterThan(b.frame.minX, framesBeforeMark[1].minX)
        XCTAssertTrue(exactUTF8(buffer.text, source))
        editor.cancelOperation(nil)
        XCTAssertTrue(widget(first) === a && widget(second) === b)
        XCTAssertEqual([a.frame, b.frame], framesBeforeMark)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: editor.convert(CGPoint(x: b.frame.maxX + 2, y: b.frame.midY), to: nil), modifierFlags: [], timestamp: 0,
            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        XCTAssertEqual(editor.sourceSelection.location, NSMaxRange(second.renderedRange), "Clicking after compacted math still uses source offsets")
        editor.setCaret(first.renderedRange.location)
        editor.moveRight(nil)
        XCTAssertNil(widget(first), "Entering the rendered range should expose source")
        XCTAssertNotNil(widget(second), "Exposing one equation should retain adjacent previews")
        XCTAssertEqual(buffer.selection.location, first.renderedRange.location + 1)
        XCTAssertTrue(exactUTF8(buffer.text, source))
    }

    @MainActor func testMountedRustWorkspaceProjectsVisibleDiagramsAndTerminalOutput() async throws {
        guard RustWorkspaceEditor.isEnabled, ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else {
            throw XCTSkip("Enable the macOS Rust workspace path and WebKit witnesses.")
        }
        _ = NSApplication.shared
        let graph = """
        <h:diagram renderer="graph">
        {"layout":{"a":{"x":10,"y":10,"w":555,"h":102}},"topology":{"nodes":[{"id":"a","label":"Source","href":"src/main.swift"}],"edges":[]}}
        </h:diagram>
        """
        let terminal = "<h:expect>\r\nHello\r\n</h:expect>"
        let source = "Start 🦔\r\n\r\n" + graph + "\n\n" + String(repeating: "separating line\n", count: 160) + terminal + "\nAfter"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        var opened: String?
        buffer.openDiagramFile = { opened = $0 }
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil)
            .frame(maxWidth: .infinity, maxHeight: .infinity))
        host.sizingOptions = []
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 760, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        let container = NSView(frame: NSRect(x: 0, y: 0, width: 760, height: 400))
        window.contentView = container
        host.frame = container.bounds
        host.autoresizingMask = [.width, .height]
        container.addSubview(host)
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let surface = try XCTUnwrap(buffer.rustEditor?.surface)
        let editor = surface.editor
        let diagrams = computeInlineMarkup(source, path: file.path).diagrams
        XCTAssertEqual(diagrams.map(\.renderer), ["graph", "terminal"])
        let first = try XCTUnwrap(diagrams.first), last = try XCTUnwrap(diagrams.last)
        func projected(_ diagram: InlineDiagram) -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-diagram:\(diagram.id)" }
        }
        func webView(_ view: NSView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { webView($0) }.first
        }
        for _ in 0..<160 {
            if buffer.diagramSizes[first.id] != nil { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        let measured = try XCTUnwrap(buffer.diagramSizes[first.id])
        let near = try XCTUnwrap(projected(first))
        let web = try XCTUnwrap(webView(near))
        for _ in 0..<160 {
            if abs(near.frame.height - ceil(measured.height)) < 1 { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(near.frame.height, ceil(measured.height), accuracy: 1)
        XCTAssertNil(projected(last), "A distant terminal must not mount")
        XCTAssertGreaterThan(near.frame.width, measured.width)
        XCTAssertTrue(editor.setSelection(NSRange(location: 2, length: 0)))
        let clip = surface.scroll.contentView
        clip.scroll(to: NSPoint(x: 0, y: 6))
        surface.scroll.reflectScrolledClipView(clip)
        let origin = clip.bounds.minY
        XCTAssertGreaterThan(origin, 0)
        let top = editor.visibleSourceRows().first?.line
        let selection = editor.sourceSelection
        window.setContentSize(NSSize(width: 390, height: 400))
        host.layoutSubtreeIfNeeded()
        for _ in 0..<160 {
            if near.frame.height < ceil(measured.height) { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertLessThan(near.frame.width, measured.width)
        XCTAssertEqual(near.frame.height, ceil(measured.height * near.frame.width / measured.width), accuracy: 1)
        XCTAssertTrue(projected(first) === near)
        XCTAssertTrue(projected(first).flatMap(webView) === web)
        XCTAssertEqual(editor.visibleSourceRows().first?.line, top)
        XCTAssertEqual(clip.bounds.minY, origin, accuracy: 1)
        XCTAssertEqual(editor.sourceSelection, selection)
        window.setContentSize(NSSize(width: 760, height: 400))
        host.layoutSubtreeIfNeeded()
        for _ in 0..<160 {
            if near.frame.height == ceil(measured.height) { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(near.frame.height, ceil(measured.height))
        XCTAssertTrue(projected(first) === near)
        _ = try await web.evaluateJavaScript("document.querySelector('svg g[role=link]').dispatchEvent(new MouseEvent('click',{bubbles:true}))")
        for _ in 0..<40 {
            if opened != nil { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(opened, "src/main.swift")
        XCTAssertTrue(editor.scroll(toLine: last.line))
        XCTAssertNil(projected(first))
        XCTAssertEqual(try XCTUnwrap(projected(last)).frame.height, 180)
        XCTAssertTrue(editor.setSelection(NSRange(location: last.range.location, length: 0)))
        XCTAssertNil(projected(last), "Moving into a preview must expose editable source")
        XCTAssertTrue(exactUTF8(buffer.text, source))
        XCTAssertEqual(editor.sourceSelection.location, last.range.location)
    }

    @MainActor func testMountedRustWorkspaceRestoresOpeningTableBeforeFullReindex() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let header = "| Name | Result |"
        let source = "Opening text\r\n\r\n" + header + "\r\n| --- | --- |\r\n| café | one |\r\n\r\n"
            + String(repeating: "A **measured** result with Unicode Δ and an exact source position.\r\n", count: 40_000)
        let file = FileNode(name: "notes.md", path: "notes.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        for _ in 0..<500 where buffer.rustEditor?.isAttached != true {
            try await Task.sleep(for: .milliseconds(2))
        }
        let surface = try XCTUnwrap(buffer.rustEditor?.surface)
        let editor = surface.editor
        let original = (source as NSString).range(of: header).location
        func grid(at offset: Int) -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-table:\(offset)" }
        }
        func waitForGrid(at offset: Int) async throws -> NSView {
            for _ in 0..<500 {
                if let grid = grid(at: offset) { return grid }
                try await Task.sleep(for: .milliseconds(10))
            }
            return try XCTUnwrap(grid(at: offset))
        }
        _ = try await waitForGrid(at: original)
        XCTAssertTrue(editor.setSelection(NSRange(location: 0, length: 0)))
        editor.insertText("😀")
        editor.insertText("!")
        let latest = "😀!" + source
        let selection = editor.sourceSelection
        let viewport = surface.scroll.contentView.bounds.origin
        let updated = try await waitForGrid(at: original + 3)
        XCTAssertTrue(updated.superview === editor)
        XCTAssertNil(grid(at: original))
        XCTAssertNil(grid(at: original + 2))
        XCTAssertFalse(exactUTF8(buffer.inlineMarkup.source, latest), "The bounded table should arrive before the full reindex")
        XCTAssertTrue(editor.document.snapshot().matchesText(latest))
        XCTAssertTrue(buffer.rustEditor?.surface === surface && editor.window === window)
        XCTAssertEqual(selection, NSRange(location: 3, length: 0))
        XCTAssertEqual(editor.sourceSelection, selection)
        XCTAssertEqual(surface.scroll.contentView.bounds.origin, viewport)
    }

    @MainActor func testMountedRustWorkspaceReusesMarkupAcrossProseCaretMoves() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let header = "| Name | Value |"
        let source = "First prose line\n\nSecond prose line\n\n" + header + "\n| --- | --- |\n| alpha | two |\n\n"
            + String(repeating: "separating line\n", count: 150) + "\n"
            + String(repeating: "A formula $x^2$ in prose.\n\n", count: 4_000)
        let file = FileNode(name: "notes.md", path: "notes.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let coordinator = try XCTUnwrap(buffer.rustEditor)
        let editor = coordinator.surface.editor
        let tableStart = (source as NSString).range(of: header).location
        func grid() -> NSView? {
            editor.subviews.first { $0.identifier?.rawValue == "rust-table:\(tableStart)" }
        }
        func waitFor(_ ready: () -> Bool) async throws {
            for _ in 0..<200 {
                if ready() { return }
                try await Task.sleep(for: .milliseconds(15))
            }
            XCTAssertTrue(ready())
        }
        try await waitFor { buffer.inlineMarkup.equations.count == 4_000 && grid() != nil }
        // Allow the exact projection and the mounted grid's size report to arrive.
        try await Task.sleep(for: .milliseconds(100))
        let mounted = try XCTUnwrap(grid())
        let generation = editor.presentationGeneration
        let secondLine = (source as NSString).range(of: "Second").location
        for offset in [3, secondLine + 1, secondLine + 5, 1] {
            XCTAssertTrue(editor.setSelection(NSRange(location: offset, length: 0)))
            try await Task.sleep(for: .milliseconds(15))
            XCTAssertEqual(editor.presentationGeneration, generation)
            XCTAssertTrue(grid() === mounted)
            XCTAssertEqual(editor.sourceSelection.location, offset)
        }

        XCTAssertTrue(editor.setSelection(NSRange(location: tableStart + 2, length: 0)))
        try await waitFor { editor.presentationGeneration != generation && grid() == nil }
        XCTAssertEqual(editor.sourceSelection.location, tableStart + 2)

        XCTAssertTrue(editor.setSelection(NSRange(location: secondLine, length: 0)))
        try await waitFor { grid() != nil }
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        XCTAssertEqual(editor.sourceSelection.location, secondLine)

        // Observe the frame before the background worker can deliver new markup.
        let retained = try XCTUnwrap(grid())
        let firstRow = (source as NSString).substring(to: tableStart).filter { $0 == "\n" }.count
        editor.insertText("\n", replacementRange: NSRange(location: 0, length: 0))
        XCTAssertTrue(editor.mountedBlock(at: firstRow + 1)?.view === retained)
        try await waitFor { retained.identifier?.rawValue == "rust-table:\(tableStart + 1)" }
        XCTAssertTrue(editor.mountedBlock(at: firstRow + 1)?.view === retained)
        editor.deleteBackward(nil)
        XCTAssertTrue(editor.mountedBlock(at: firstRow)?.view === retained)
    }

    @MainActor func testMountedRustWorkspaceProjectsVisibleTablesAndEquations() async throws {
        guard RustWorkspaceEditor.isEnabled, ProcessInfo.processInfo.environment["HICKORY_NATIVE_WEBVIEW_TEST"] == "1" else {
            throw XCTSkip("Enable the macOS Rust workspace path and WebKit witnesses.")
        }
        _ = NSApplication.shared
        let source = "Start **bold** and *emphasis*.\n\n| Name | Value |\n| --- | --- |\n| alpha | two |\n\n<h:math>\nx^2 + y^2\n</h:math>\n\n<h:math>\nq^2\n</h:math> keep this text\n\n"
            + String(repeating: "separating line\n", count: 150) + "\n<h:math>\nz^2\n</h:math>\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let coordinator = try XCTUnwrap(buffer.rustEditor)
        let editor = coordinator.surface.editor
        XCTAssertTrue(editor.window === window)
        XCTAssertTrue(editor.setSelection(NSRange(location: 3, length: 0)))
        func firstRowPixels() throws -> Data {
            let row = try XCTUnwrap(editor.visibleSourceRows().first)
            let rect = NSRect(x: 0, y: 0, width: min(350, editor.bounds.width), height: row.height)
            let bitmap = try XCTUnwrap(editor.bitmapImageRepForCachingDisplay(in: rect))
            editor.cacheDisplay(in: rect, to: bitmap)
            return try XCTUnwrap(bitmap.representation(using: .png, properties: [:]))
        }
        let unstyled = try firstRowPixels()

        func waitFor(_ ready: () -> Bool) async throws {
            for _ in 0..<160 {
                if ready() { return }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        func projected(_ key: String) -> NSView? { editor.subviews.first { $0.identifier?.rawValue == key } }
        func webView(_ view: NSView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { webView($0) }.first
        }
        let parsed = computeInlineMarkup(source, path: file.path)
        let table = try XCTUnwrap(inlineTables(parsed).first)
        XCTAssertEqual(parsed.equations.count, 3)
        let near = try XCTUnwrap(parsed.equations.first)
        let adjacentProse = try XCTUnwrap(parsed.equations.dropFirst().first)
        let far = try XCTUnwrap(parsed.equations.last)
        let gridKey = "rust-table:\(table.id)", nearKey = "rust-equation:\(near.id)", farKey = "rust-equation:\(far.id)"
        try await waitFor { projected(gridKey) != nil && projected(nearKey).flatMap(webView) != nil }
        let grid = try XCTUnwrap(projected(gridKey))
        let formula = try XCTUnwrap(projected(nearKey))
        XCTAssertGreaterThan(formula.frame.minY, grid.frame.minY)
        let snapshot = editor.document.snapshot()
        let beforeTable = try XCTUnwrap(snapshot.line(1)).lowerBound
        let afterTable = try XCTUnwrap(snapshot.line(5)).lowerBound
        editor.setCaret(beforeTable)
        editor.moveDown(nil)
        XCTAssertEqual(editor.sourceSelection.location, afterTable)
        editor.moveUp(nil)
        XCTAssertEqual(editor.sourceSelection.location, beforeTable)
        XCTAssertTrue(projected(gridKey) === grid, "Navigation should keep the table projected")
        editor.setCaret(3)
        XCTAssertNil(projected(farKey), "Offscreen equations must not create WebKit views")
        XCTAssertEqual(editor.sourceSelection, NSRange(location: 3, length: 0))
        XCTAssertNotEqual(try firstRowPixels(), unstyled, "Delayed inline marks should repaint the source row")
        let web = try XCTUnwrap(webView(formula))
        var typeset = false
        for _ in 0..<160 {
            if (try? await web.evaluateJavaScript("Boolean(document.querySelector('.katex'))")) as? Bool == true {
                typeset = true
                break
            }
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertTrue(typeset, "The mounted equation should contain KaTeX output")
        XCTAssertTrue(editor.scroll(toLine: adjacentProse.line))
        XCTAssertTrue(editor.visibleSourceRows().contains { $0.line == adjacentProse.line + 2 })
        XCTAssertNil(projected("rust-equation:\(adjacentProse.id)"), "An equation must leave neighboring text visible")
        XCTAssertTrue(editor.scroll(toLine: far.line))
        try await waitFor { projected(farKey) != nil }
        XCTAssertNotNil(projected(farKey))
        XCTAssertNil(projected(nearKey))
        XCTAssertNil(projected(gridKey))
        let firstVisibleLine = editor.visibleSourceRows().first?.line
        let mountedFar = projected(farKey)
        let farTop = try XCTUnwrap(mountedFar).frame.minY
        let heightIncrease: CGFloat = 60
        buffer.tableHeights[table.id] = (buffer.tableHeights[table.id] ?? table.height) + heightIncrease
        buffer.renderMarkup?()
        // A WebKit height report can arrive before the table projection is installed.
        try await waitFor { if let formula = projected(farKey) { return formula.frame.minY > farTop + heightIncrease / 2 }; return false }
        XCTAssertTrue(projected(farKey) === mountedFar, "A geometry update must retain the visible WebKit view")
        XCTAssertGreaterThan(try XCTUnwrap(projected(farKey)).frame.minY, farTop + heightIncrease / 2)
        XCTAssertEqual(editor.visibleSourceRows().first?.line, firstVisibleLine)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: 3, length: 0))
        XCTAssertTrue(editor.scroll(toLine: 0))
        try await waitFor { projected(gridKey) != nil }

        // A new formatting index can invalidate the projection even when its text is identical.
        buffer.inlineMarkup = InlineSnapshot(source: source)
        buffer.renderMarkup?()
        try await waitFor { projected(gridKey) == nil }
        XCTAssertNil(projected(gridKey))
        XCTAssertEqual(editor.sourceSelection, NSRange(location: 3, length: 0))
        buffer.inlineMarkup = parsed
        buffer.renderMarkup?()
        try await waitFor { projected(gridKey) != nil }
        XCTAssertNotNil(projected(gridKey))

        let cell = try XCTUnwrap(table.rows.last?.first)
        let manager = try XCTUnwrap(editor.undoManager)
        manager.groupsByEvent = false
        manager.beginUndoGrouping()
        XCTAssertTrue(buffer.applyTableEdit?(NativeSourceEdit(range: cell.range, text: "saved"), source) == true)
        manager.endUndoGrouping()
        XCTAssertTrue(exactUTF8(buffer.text, source.replacingOccurrences(of: "alpha", with: "saved")))
        XCTAssertEqual(buffer.selection, NSRange(location: 3, length: 0))
        XCTAssertNil(projected(gridKey), "A widget from an obsolete source revision must be removed")
        XCTAssertFalse(buffer.applyTableEdit?(NativeSourceEdit(range: cell.range, text: "obsolete"), source) == true)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, source))
        try await waitFor { projected(nearKey) != nil }
        XCTAssertTrue(editor.setSelection(NSRange(location: near.range.location, length: 0)))
        XCTAssertNil(projected(nearKey), "Moving into the equation must expose editable source")
        XCTAssertEqual(buffer.selection.location, near.range.location)
    }

    #if HICKORY_EDITOR_COLLABORATION
    @MainActor func testMountedRustWorkspaceStartupJoinsRoomInPlace() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard environment["HICKORY_RUST_ROOM"] == "1", let origin = environment["HICKORY_TEST_NATIVE_ROOM_ORIGIN"] else {
            throw XCTSkip("Use the opt-in macOS room editor and a disposable Hickory workspace.")
        }
        _ = NSApplication.shared
        let engine = try Engine(address: origin)
        let path = "startup-room.md"
        let early = try await engine.startupSource(path)
        let reading = StartupSourceObservation(origin: engine.origin, root: early.root_path, workspace: early.workspace_id)
        let provisional = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: provisional, text: FileText(path: path, content: early.content, hash: ""),
                                    startupObservation: reading)
        let workspace = Workspace()
        workspace.engine = engine
        workspace.buffers[path] = buffer
        workspace.showSource(path)
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let surface = try XCTUnwrap(buffer.rustEditor?.surface)
        let editor = surface.editor
        let earlySnapshot = editor.document.snapshot()
        XCTAssertTrue(earlySnapshot.matchesText(early.content))
        XCTAssertTrue(editor.scroll(toLine: 70))
        let line = try XCTUnwrap(earlySnapshot.line(70))
        let selection = NSRange(location: line.lowerBound + 1, length: 3)
        XCTAssertTrue(editor.setSelection(selection, reveal: false))
        let viewport = surface.scroll.contentView.bounds.origin
        XCTAssertGreaterThan(viewport.y, 0)
        editor.insertText("refused")
        XCTAssertTrue(editor.document.snapshot().matchesText(early.content))
        XCTAssertNil(buffer.confirmLiveSave)

        await workspace.refresh()
        XCTAssertNil(buffer.startupObservation)
        let deadline = ContinuousClock.now.advanced(by: .seconds(10))
        while buffer.liveRoomStatus != "Live room · saved" && ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertEqual(buffer.liveRoomStatus, "Live room · saved")
        XCTAssertTrue(buffer.rustEditor?.surface === surface)
        XCTAssertTrue(editor.window === window)
        XCTAssertEqual(editor.sourceSelection, selection)
        XCTAssertEqual(surface.scroll.contentView.bounds.origin, viewport)
        XCTAssertTrue(editor.document.snapshot().matchesText(early.content))

        XCTAssertTrue(editor.setSelection(NSRange(location: 0, length: 0)))
        editor.insertText("?")
        await workspace.save()
        XCTAssertFalse(buffer.liveRoomPending)
        XCTAssertFalse(buffer.dirty)
        let observed = try await engine.file(buffer.file)
        XCTAssertTrue(exactUTF8(observed.content, "?" + early.content))
    }

    @MainActor func testMountedRustWorkspaceRoomConfirmsExactDiskBytes() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard environment["HICKORY_RUST_ROOM"] == "1", let origin = environment["HICKORY_TEST_NATIVE_ROOM_ORIGIN"] else {
            throw XCTSkip("Use the opt-in macOS room editor and a disposable Hickory workspace.")
        }
        _ = NSApplication.shared
        let engine = try Engine(address: origin)
        let tree = try await engine.files()
        let file = try XCTUnwrap(tree.tree.first { $0.path == "room.md" })
        let baseline = try await engine.file(file)
        let workspace = Workspace()
        workspace.engine = engine
        await workspace.open(file)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        XCTAssertTrue(editor.document.snapshot().matchesText(baseline.content))
        XCTAssertNotNil(buffer.confirmLiveSave)
        func waitForSaved() async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(10))
            while buffer.liveRoomStatus != "Live room · saved" {
                guard ContinuousClock.now < deadline else {
                    throw EngineError(message: "Room save status is \(buffer.liveRoomStatus ?? "missing"), \(buffer.error)")
                }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        try await waitForSaved()
        XCTAssertTrue(editor.window === window)
        XCTAssertFalse(buffer.canUndoSource?() ?? true, "Room admission is outside local undo history")
        XCTAssertTrue(editor.setSelection(NSRange(location: 0, length: 0)))
        editor.insertText("!")
        let expected = "!" + baseline.content
        XCTAssertTrue(buffer.sourceRevision.matches(expected))
        XCTAssertTrue(buffer.liveRoomPending)
        XCTAssertTrue(buffer.dirty)
        await workspace.save()
        try await waitForSaved()
        XCTAssertFalse(buffer.liveRoomPending)
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(exactUTF8(buffer.base, expected))
        let confirmed = try await engine.file(file)
        XCTAssertTrue(exactUTF8(confirmed.content, expected))

        var address = try XCTUnwrap(URLComponents(url: engine.origin, resolvingAgainstBaseURL: false))
        address.scheme = "ws"
        address.path = "/api/ws"
        let id = try XCTUnwrap(file.doc_id)
        address.queryItems = [URLQueryItem(name: "doc", value: "doc:" + id)]
        let peer = try XCTUnwrap(RustEditorSurface(replica: RustEditorReplica(), savedPreview: expected,
                                                 font: .monospacedSystemFont(ofSize: 13, weight: .regular)))
        let endpoint = try XCTUnwrap(address.url)
        let peerRoom = try XCTUnwrap(RustEditorRoom(surface: peer, endpoint: endpoint))
        let deadline = ContinuousClock.now.advanced(by: .seconds(8))
        while peerRoom.state != .synced && ContinuousClock.now < deadline { try await Task.sleep(for: .milliseconds(25)) }
        XCTAssertEqual(peerRoom.state, .synced)
        peer.editor.insertText("?")
        let merged = "?" + expected
        while !buffer.sourceRevision.matches(merged) && ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertTrue(buffer.sourceRevision.matches(merged))
        await workspace.save()
        try await waitForSaved()
        XCTAssertTrue(exactUTF8(buffer.base, merged))

        func waitForPeer(_ expected: String) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(8))
            while !peer.editor.document.snapshot().matchesText(expected) && ContinuousClock.now < deadline {
                try await Task.sleep(for: .milliseconds(25))
            }
            XCTAssertTrue(peer.editor.document.snapshot().matchesText(expected))
        }
        XCTAssertTrue(buffer.canUndoSource?() == true)
        XCTAssertTrue(buffer.undoSource?() == true)
        let undone = "?" + baseline.content
        XCTAssertTrue(buffer.sourceRevision.matches(undone))
        XCTAssertTrue(buffer.liveRoomPending)
        await workspace.save()
        try await waitForSaved()
        try await waitForPeer(undone)
        let undoReceipt = try await engine.file(file)
        XCTAssertTrue(exactUTF8(undoReceipt.content, undone))
        XCTAssertFalse(buffer.canUndoSource?() ?? true)
        XCTAssertTrue(buffer.canRedoSource?() == true)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(buffer.sourceRevision.matches(merged))
        await workspace.save()
        try await waitForSaved()
        try await waitForPeer(merged)
        XCTAssertFalse(buffer.canRedoSource?() ?? true)
        await peerRoom.close()

        buffer.file.path = "retired.md"
        editor.insertText("refused")
        XCTAssertEqual(buffer.liveRoomStatus, "Live room · reopen source")
        XCTAssertTrue(editor.document.snapshot().matchesText(merged))
        let unchanged = try await engine.file(file)
        XCTAssertTrue(exactUTF8(unchanged.content, merged))
    }
    #endif

    @MainActor func testMountedRustFindStreamsLiteralAcrossWindowEdge() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace path.") }
        _ = NSApplication.shared
        let root = (0..<4).reduce(URL(fileURLWithPath: #filePath)) { url, _ in url.deletingLastPathComponent() }
        let demo = try String(contentsOf: root.appendingPathComponent("examples/projects/blazor-todos/README.md"), encoding: .utf8)
        let prefix = String(repeating: "x", count: 65_535)
        let needle = "🐝 find-window marker\r\n"
        let source = prefix + needle + String(repeating: demo, count: 128) + needle
        let file = FileNode(name: "large-search.md", path: "large-search.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let openingEditor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 350),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { window.contentView = nil }
        let opened = openingEditor.document.snapshot()
        let clean = buffer.searchSourceRevision
        XCTAssertTrue(clean.isRetained)
        XCTAssertFalse(clean.hasMaterializedText)
        let caseless = NativeSearchRequest(source: clean, query: needle.uppercased(), replacement: "changed",
                                           caseSensitive: false, regex: false)
        XCTAssertEqual(nativeSearch(caseless).edits.map(\.range), [
            NSRange(location: prefix.utf16.count, length: needle.utf16.count),
            NSRange(location: source.utf16.count - needle.utf16.count, length: needle.utf16.count),
        ])
        XCTAssertFalse(clean.hasMaterializedText)
        let firstMatch = NSRange(location: prefix.utf16.count, length: needle.utf16.count)
        XCTAssertTrue(buffer.selectRetainedSearchRange?(firstMatch, clean) == true)
        XCTAssertTrue(openingEditor.replace(0..<1, in: opened, with: "y"))
        let exact = buffer.searchSourceRevision
        let reopened = try XCTUnwrap(RustWorkspaceEditor(buffer))
        window.contentView = reopened.surface.scroll
        let editor = reopened.surface.editor
        let request = NativeSearchRequest(source: exact, query: needle, replacement: "replacement\r\n",
                                          caseSensitive: true, regex: false, revision: buffer.sourceEditIdentity)
        let result = nativeSearch(request)
        XCTAssertEqual(result.error, "")
        XCTAssertEqual(result.edits.map(\.range), [
            firstMatch,
            NSRange(location: source.utf16.count - needle.utf16.count, length: needle.utf16.count),
        ])
        XCTAssertFalse(exact.hasMaterializedText)
        let first = try XCTUnwrap(result.edits.first)
        XCTAssertTrue(buffer.selectRetainedSearchRange?(first.range, exact) == true)
        XCTAssertEqual(editor.sourceSelection, first.range)
        XCTAssertTrue(buffer.applyRetainedSearchEdits?(result.edits, exact) == true)
        XCTAssertFalse(buffer.selectRetainedSearchRange?(first.range, exact) ?? true)
        XCTAssertFalse(buffer.applyRetainedSearchEdits?(result.edits, exact) ?? true)
        XCTAssertFalse(exact.hasMaterializedText)
        XCTAssertFalse(buffer.sourceRevision.hasMaterializedText)
        let expected = "y" + source.dropFirst()
        XCTAssertTrue(editor.document.snapshot().matchesText(expected.replacingOccurrences(of: needle, with: request.replacement)))
    }

    @MainActor func testMountedRustFindMatchesFoundationUnicodeCaseFolding() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace path.") }
        _ = NSApplication.shared
        let source = String(repeating: "x", count: 65_535) + "FFIﬃ Straße STRASSE 🐝𐐀 𐐨🐝 [Find] [FIND]"
        let file = FileNode(name: "fold-search.md", path: "fold-search.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let exact = ExactSourceText(host.surface.editor.document.snapshot())
        for (query, lengths) in [("ﬃ", [3, 1]), ("STRASSE", [6, 7]), ("𐐨", [2, 2]), ("[find]", [6, 6])] {
            let reference = NativeSearchRequest(source: source, query: query, replacement: "changed",
                                                caseSensitive: false, regex: false)
            let baseline = nativeSearch(reference)
            XCTAssertEqual(baseline.edits.map(\.range.length), lengths)
            var retained = reference
            retained.source = exact
            let found = nativeSearch(retained)
            XCTAssertEqual(found.error, baseline.error)
            XCTAssertEqual(found.edits, baseline.edits)
        }
        let dense = nativeSearch(NativeSearchRequest(source: exact, query: "X", replacement: "changed",
                                                    caseSensitive: false, regex: false))
        XCTAssertFalse(dense.error.isEmpty)
        XCTAssertTrue(dense.edits.isEmpty)
        XCTAssertFalse(exact.hasMaterializedText)
    }

    @MainActor func testMountedRustMarkdownFontChangeKeepsSourceAnchorAndUndo() throws {
        _ = NSApplication.shared
        let source = String(repeating: "An authored paragraph.\n\n", count: 100)
        let file = FileNode(name: "Readme.md", path: "Readme.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 380, height: 160),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { window.contentView = nil }
        try XCTUnwrap(editor.undoManager).groupsByEvent = false
        let first = NSRange(location: 0, length: 2)
        XCTAssertEqual((editor.accessibilityAttributedString(for: first)?.attribute(.font, at: 0, effectiveRange: nil) as? NSFont)?.fontName,
                       "OpenSans-Regular")
        XCTAssertTrue(buffer.applySourceEdits?([NativeSourceEdit(range: first, text: "My")], source) == true)
        let draft = buffer.text
        let selection = NSRange(location: 120, length: 3)
        XCTAssertTrue(editor.setSelection(selection, reveal: false))
        XCTAssertTrue(editor.scroll(toLine: 40))
        let firstVisibleLine = try XCTUnwrap(editor.visibleSourceRows().first?.line)
        let revision = buffer.sourceEditIdentity
        let chosen = IDEEditorTheme(proseFont: .serif)
        host.applyTheme(chosen)
        XCTAssertEqual(editor.accessibilityAttributedString(for: first)?.attribute(.font, at: 0, effectiveRange: nil) as? NSFont, chosen.prose())
        XCTAssertEqual(editor.visibleSourceRows().first?.line, firstVisibleLine)
        XCTAssertEqual(editor.sourceSelection, selection)
        XCTAssertEqual(buffer.sourceEditIdentity, revision)
        XCTAssertEqual(buffer.text, draft)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertEqual(buffer.text, source)
    }

    @MainActor func testMountedRustFindBatchAndElementDraftShareNativeUndo() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace path.") }
        _ = NSApplication.shared
        let source = "😀😀name=12\r\nname=34\r\n"
        let file = FileNode(name: "search.md", path: "search.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 350),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { window.contentView = nil }
        try XCTUnwrap(editor.undoManager).groupsByEvent = false
        let originalSelection = NSRange(location: source.utf16.count, length: 0)
        XCTAssertTrue(editor.setSelection(originalSelection))

        let request = NativeSearchRequest(source: source, query: #"(😀)|name=(\d+)"#,
                                          replacement: "$2", caseSensitive: true, regex: true)
        let edits = nativeSearch(request).edits
        XCTAssertEqual(edits.count, 4)
        let splitEmoji = NativeSourceEdit(range: NSRange(location: 3, length: 1), text: "bad")
        XCTAssertFalse(buffer.applySourceEdits?([try XCTUnwrap(edits.first), splitEmoji], source) ?? true)
        XCTAssertTrue(exactUTF8(buffer.text, source))
        XCTAssertTrue(buffer.applySourceEdits?(edits, source) == true)
        let replaced = "12\r\n34\r\n"
        XCTAssertTrue(exactUTF8(buffer.text, replaced))
        XCTAssertFalse(buffer.applySourceEdits?(edits, source) ?? true)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, source))
        XCTAssertEqual(editor.sourceSelection, originalSelection)
        XCTAssertFalse(buffer.canUndoSource?() ?? true)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, replaced))

        editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0),
                             replacementRange: NSRange(location: 0, length: 0))
        let insertion = NativeSourceEdit(range: NSRange(location: 0, length: 0), text: "## ")
        let selected = NSRange(location: 3, length: 0)
        XCTAssertFalse(buffer.applyElementDraft?(insertion, replaced, selected) ?? true)
        XCTAssertTrue(editor.isComposingText)
        editor.cancelOperation(nil)
        XCTAssertTrue(buffer.applyElementDraft?(insertion, replaced, selected) == true)
        XCTAssertEqual(buffer.text, "## " + replaced)
        XCTAssertEqual(editor.sourceSelection, selected)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, replaced))
        XCTAssertEqual(buffer.base, source)
    }

    @MainActor func testMountedRustReviewedWorkspaceDraftsPreserveViewAndUndo() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace path.") }
        _ = NSApplication.shared
        let workspace = Workspace()
        let original = (0..<100).map { "line \($0)\r\n" }.joined()
        let other = "😀name\r\n"
        func mount(_ path: String, _ text: String) throws -> (DocumentBuffer, RustWorkspaceEditor, NSWindow) {
            let file = FileNode(name: path, path: path, dir: false)
            let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: text, hash: "fixture"))
            let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
            let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 350),
                                  styleMask: [.titled], backing: .buffered, defer: false)
            window.contentView = host.surface.scroll
            try XCTUnwrap(host.surface.editor.undoManager).groupsByEvent = false
            workspace.buffers[path] = buffer
            return (buffer, host, window)
        }
        let (first, firstHost, firstWindow) = try mount("a.md", original)
        let (second, secondHost, secondWindow) = try mount("b.md", other)
        defer { firstWindow.contentView = nil; secondWindow.contentView = nil }
        let editor = firstHost.surface.editor
        let otherEditor = secondHost.surface.editor
        let selection = (original as NSString).range(of: "line 65")
        XCTAssertTrue(editor.setSelection(selection, reveal: false))
        XCTAssertTrue(editor.scroll(toLine: 20))
        let top = try XCTUnwrap(editor.visibleSourceRows().first?.line)

        let inserted = "inserted\r\n"
        let insertion = SourceReplacement(from: 0, to: 0, text: inserted)
        let patch = SourcePatch(path: "b.md", before: other, after: "😀renamed\r\n",
                                edits: [SourceReplacement(from: 2, to: 6, text: "renamed")])
        let plan = ChangePlan(title: "Reviewed drafts", patches: [
            SourcePatch(path: "a.md", before: original, after: inserted + original, edits: [insertion]),
            patch,
        ])

        otherEditor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0),
                                  replacementRange: NSRange(location: 2, length: 0))
        XCTAssertTrue(otherEditor.isComposingText)
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(plan))
        XCTAssertEqual(first.text, original)
        XCTAssertTrue(editor.document.snapshot().matchesText(original))
        XCTAssertEqual(second.text, other)
        otherEditor.cancelOperation(nil)

        var forged = plan
        forged.patches[1].after = "unreviewed"
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(forged))
        forged.patches[1] = patch
        forged.patches[1].edits = [SourceReplacement(from: 1, to: 6, text: "renamed")]
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(forged))
        XCTAssertEqual(first.text, original)
        XCTAssertEqual(second.text, other)

        XCTAssertEqual(try workspace.applyWorkspacePlan(plan), "")
        XCTAssertTrue(firstWindow.contentView === firstHost.surface.scroll)
        XCTAssertTrue(editor.document.snapshot().matchesText(inserted + original))
        XCTAssertTrue(otherEditor.document.snapshot().matchesText(patch.after))
        XCTAssertEqual(first.text, inserted + original)
        XCTAssertEqual(second.text, patch.after)
        XCTAssertEqual(editor.sourceSelection, NSRange(location: selection.location + inserted.utf16.count,
                                                       length: selection.length))
        XCTAssertEqual(editor.visibleSourceRows().first?.line, top + 1)

        XCTAssertTrue(first.undoSource?() == true)
        XCTAssertEqual(first.text, original)
        XCTAssertEqual(editor.sourceSelection, selection)
        XCTAssertEqual(editor.visibleSourceRows().first?.line, top)
        XCTAssertThrowsError(try workspace.applyWorkspacePlan(invertChangePlan(plan)))
        XCTAssertEqual(second.text, patch.after)
        XCTAssertTrue(first.redoSource?() == true)
        XCTAssertEqual(try workspace.applyWorkspacePlan(invertChangePlan(plan)), "")
        XCTAssertEqual(first.text, original)
        XCTAssertEqual(second.text, other)

        XCTAssertTrue(first.adoptSourceDraft?(original, inserted + original, insertion) == true)
        XCTAssertEqual(first.text, inserted + original)
        XCTAssertEqual(editor.visibleSourceRows().first?.line, top + 1)
        XCTAssertTrue(first.undoSource?() == true)
        XCTAssertEqual(first.text, original)
        XCTAssertEqual(first.base, original)
        XCTAssertEqual(second.base, other)
    }

    @MainActor func testMountedRustSemanticColorsAreRevisionScoped() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace path.") }
        _ = NSApplication.shared
        let text = "😀 let value = 4\n" + String(repeating: "next line\n", count: 60)
        let file = FileNode(name: "code.swift", path: "code.swift", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: text, hash: "fixture"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 350),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        let token = (text as NSString).range(of: "value")
        let caret = NSRange(location: NSMaxRange(token), length: 0)
        XCTAssertTrue(editor.setSelection(caret))
        let origin = host.surface.scroll.contentView.bounds.origin
        func color(at offset: Int) -> NSColor? {
            editor.accessibilityAttributedString(for: NSRange(location: offset, length: 1))?
                .attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor
        }
        func waitForColor(_ expected: NSColor, at offset: Int) async throws {
            for _ in 0..<100 where color(at: offset) != expected {
                try await Task.sleep(for: .milliseconds(10))
            }
            XCTAssertEqual(color(at: offset), expected)
        }

        let invalid = NativeSemanticToken(range: NSRange(location: 1, length: 1), kind: "keyword")
        buffer.renderLanguage?([invalid, NativeSemanticToken(range: token, kind: "function")], text)
        try await waitForColor(.systemBlue, at: token.location)
        XCTAssertEqual(editor.sourceSelection, caret)
        XCTAssertEqual(host.surface.scroll.contentView.bounds.origin, origin)
        XCTAssertFalse(buffer.canUndoSource?() ?? true)

        // A marked insertion shifts existing tokens without publishing new source.
        editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0), replacementRange: NSRange(location: 0, length: 0))
        XCTAssertEqual(buffer.text, text)
        XCTAssertEqual(color(at: token.location + 1), .systemBlue)
        editor.cancelOperation(nil)

        editor.insertText("!")
        XCTAssertEqual(color(at: token.location), .textColor)
        let current = buffer.text
        buffer.renderLanguage?([NativeSemanticToken(range: token, kind: "type")], current)
        buffer.renderLanguage?([NativeSemanticToken(range: token, kind: "string")], text)
        try await waitForColor(.systemPurple, at: token.location)
        buffer.renderLanguage?([], current)
        try await waitForColor(.textColor, at: token.location)
    }

    @MainActor func testMountedRustWorkspaceEditsAndGuardedSave() async throws {
        guard ProcessInfo.processInfo.environment["HICKORY_RUST_EDITOR"] == "1" else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let original = "🐝\r\nalpha\n" + String(repeating: "a source row\n", count: 400)
        let edited = "🐝\r\nXalpha\n" + String(repeating: "a source row\n", count: 400)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let reading = StartupSourceObservation(origin: URL(string: "http://rust-workspace.invalid")!, root: "/fixture")
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: original, hash: "original-hash"), startupObservation: reading)
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        for _ in 0..<40 where buffer.visibleDebugLines.isEmpty { try await Task.sleep(for: .milliseconds(25)) }
        let coordinator = try XCTUnwrap(buffer.rustEditor)
        let editor = coordinator.surface.editor
        XCTAssertTrue(editor.window === window)
        XCTAssertEqual(buffer.visibleDebugLines.first?.line, 0)
        let initial = editor.document.snapshot()
        XCTAssertEqual(initial.string(in: 0..<0), "")
        XCTAssertNil(initial.string(in: 0..<1))
        XCTAssertEqual(initial.string(in: 0..<4).map { Array($0.utf8) }, Array("🐝\r\n".utf8))
        for offset in [0, 2, 3, 4, initial.length] {
            XCTAssertEqual(coordinator.indexedPosition(at: offset), languagePosition(original, offset))
        }
        XCTAssertTrue(window.makeFirstResponder(editor))
        editor.setCaret(5)
        let click = try XCTUnwrap(NSEvent.mouseEvent(with: .leftMouseDown,
            location: editor.convert(CGPoint(x: 5, y: 4), to: nil), modifierFlags: [], timestamp: 0,
            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
        editor.mouseDown(with: click)
        XCTAssertEqual(buffer.selection, NSRange(location: 0, length: 0))
        XCTAssertTrue(editor.setSelection(NSRange(location: 4, length: 0)))
        editor.insertText("refused")
        XCTAssertEqual(buffer.text, original)
        XCTAssertFalse(buffer.dirty)
        buffer.startupObservation = nil
        let history = try XCTUnwrap(editor.undoManager)
        history.groupsByEvent = false
        history.beginUndoGrouping()
        let unspecified = NSRange(location: NSNotFound, length: 0)
        editor.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        XCTAssertEqual(buffer.sourceEditorState?()?.composing, true)
        XCTAssertEqual(buffer.text, original)
        XCTAssertFalse(buffer.dirty)
        let reviewed = NativeSourceEdit(range: NSRange(location: 4, length: 0), text: "reviewed")
        XCTAssertFalse(buffer.applySourceEdits?([reviewed], original) == true)
        editor.insertText("X", replacementRange: unspecified)
        history.endUndoGrouping()
        XCTAssertEqual(buffer.sourceEditorState?()?.composing, false)
        XCTAssertTrue(exactUTF8(buffer.text, edited))
        XCTAssertTrue(buffer.dirty)
        XCTAssertEqual(buffer.selection, NSRange(location: 5, length: 0))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertEqual(buffer.text, original)
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, edited))

        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [RustWorkspaceSaveProtocol.self]
        let engine = try Engine(address: reading.origin.absoluteString, session: URLSession(configuration: configuration))
        RustWorkspaceSaveProtocol.requests = 0
        RustWorkspaceSaveProtocol.expected = edited
        await buffer.save(using: engine)
        XCTAssertEqual(RustWorkspaceSaveProtocol.requests, 0)
        XCTAssertTrue(buffer.dirty)
        buffer.savedGuard = "original-guard"
        await buffer.save(using: engine)
        XCTAssertEqual(RustWorkspaceSaveProtocol.requests, 1)
        XCTAssertEqual(buffer.savedGuard, "saved-guard", buffer.error)
        XCTAssertFalse(buffer.dirty, buffer.error)

        let beforeUpdate = editor.document.snapshot()
        buffer.text = "new authority\n"
        XCTAssertNil(coordinator.indexedPosition(at: 0))
        XCTAssertFalse(editor.replace(0..<0, in: beforeUpdate, with: "stale"))
        for _ in 0..<40 where buffer.sourceEditorState?()?.source != buffer.text {
            host.layoutSubtreeIfNeeded()
            try await Task.sleep(for: .milliseconds(25))
        }
        XCTAssertTrue(editor === buffer.rustEditor?.surface.editor && editor.window === window)
        XCTAssertEqual(buffer.sourceEditorState?()?.source, "new authority\n")
        XCTAssertFalse(editor.replace(0..<0, in: beforeUpdate, with: "stale"))
        XCTAssertFalse(history.canUndo)
    }

    @MainActor func testMountedRustWorkspaceAdoptsRetainedDraftWithoutFlattening() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the macOS Rust workspace path.") }
        _ = NSApplication.shared
        let root = (0..<4).reduce(URL(fileURLWithPath: #filePath)) { url, _ in url.deletingLastPathComponent() }
        let demo = try String(contentsOf: root.appendingPathComponent("examples/projects/blazor-todos/README.md"), encoding: .utf8)
        let fixture = String(repeating: demo, count: 128) + "\r\nRetained tail 🐝\r\n"
        let font = NSFont.monospacedSystemFont(ofSize: 13, weight: .regular)
        let seed = try XCTUnwrap(RustEditorSurface(text: fixture, font: font))
        let original = seed.editor.document.snapshot()
        XCTAssertGreaterThan(original.length, RustWorkspaceEditor.retainedDraftThreshold)
        let retained = ExactSourceText(original)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: fixture, hash: "fixture"))
        buffer.publishNativeSource(retained)
        XCTAssertFalse(retained.hasMaterializedText)

        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer))
        let window = NSWindow(contentRect: NSRect(x: 30, y: 30, width: 650, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        host.displayIfNeeded()
        let coordinator = try XCTUnwrap(buffer.rustEditor)
        let editor = coordinator.surface.editor
        XCTAssertTrue(editor.window === window)
        let mounted = editor.document.snapshot()
        XCTAssertFalse(editor.replace(0..<0, in: original, with: "foreign"),
                       "The mounted view must own a distinct edit revision")
        XCTAssertTrue(mounted.hasSameText(as: original))
        XCTAssertTrue(editor.scroll(toLine: mounted.lineCount - 2))
        let state = try XCTUnwrap(buffer.sourceEditorState?())
        XCTAssertTrue(state.attached)
        XCTAssertEqual(state.sourceRevision, retained)
        XCTAssertFalse(retained.hasMaterializedText, "Mount, seek and metadata must keep the draft in the rope")

        let replacement = try XCTUnwrap(RustEditorSurface(snapshot: original, font: font))
        XCTAssertTrue(replacement.editor.replace(original.length..<original.length,
                                                  in: replacement.editor.document.snapshot(), with: "later"))
        let next = ExactSourceText(replacement.editor.document.snapshot())
        buffer.publishNativeSource(next)
        buffer.selection = NSRange(location: original.length, length: 0)
        coordinator.synchronize()
        XCTAssertTrue(coordinator.surface.editor === editor && editor.window === window)
        XCTAssertEqual(editor.sourceSelection, buffer.selection)
        XCTAssertEqual(editor.document.snapshot().string(in: original.length..<(original.length + 5)), "later")
        XCTAssertFalse(editor.replace(0..<0, in: mounted, with: "obsolete"))
        XCTAssertFalse(next.hasMaterializedText, "Adopting a retained revision must keep the rope intact")
        XCTAssertEqual(original.string(in: (original.length - 2)..<original.length), "\r\n")
    }

    @MainActor func testMountedRustWorkspaceAutomaticallyOpensLargePlainFile() async throws {
        guard ProcessInfo.processInfo.environment["HICKORY_RUST_EDITOR"] == nil else {
            throw XCTSkip("Unset the runtime editor override to exercise automatic routing.")
        }
        let threshold = 8 * 1024 * 1024
        XCTAssertFalse(RustWorkspaceEditor.shouldMount(path: "build.log", byteCount: threshold - 1))
        XCTAssertTrue(RustWorkspaceEditor.shouldMount(path: "build.log", byteCount: threshold))
        XCTAssertTrue(RustWorkspaceEditor.shouldMount(path: "example.cs", byteCount: threshold))
        XCTAssertFalse(RustWorkspaceEditor.shouldMount(path: "README.MD", byteCount: 199_999))
        XCTAssertTrue(RustWorkspaceEditor.shouldMount(path: "README.MD", byteCount: 200_000))

        _ = NSApplication.shared
        let row = "2026-11-29 INFO Rendering the workspace source viewport at a distant line.\r\n"
        let source = String(repeating: row, count: threshold / row.utf8.count + 1) + "last row 🐝\r\n"
        let file = FileNode(name: "build-output", path: "build-output", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "Old opening revision\r\n" + source, hash: "fixture"))
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 650, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }
        host.layoutSubtreeIfNeeded()
        host.displayIfNeeded()
        let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
        XCTAssertTrue(editor.window === window)
        let opening = editor.document.snapshot()
        XCTAssertTrue(opening.matchesText("Old opening revision\r\n" + source))
        XCTAssertTrue(window.makeFirstResponder(editor))
        let firstHistory = try XCTUnwrap(editor.undoManager)
        firstHistory.groupsByEvent = false
        editor.setCaret(0)
        firstHistory.beginUndoGrouping()
        editor.insertText("!")
        firstHistory.endUndoGrouping()
        XCTAssertTrue(buffer.dirty)
        XCTAssertEqual(editor.document.snapshot().string(in: 0..<1), "!")
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(editor.document.snapshot().hasSameText(as: opening))
        XCTAssertFalse(buffer.dirty)

        buffer.base = source
        buffer.text = source
        for _ in 0..<500 {
            if editor.document.snapshot().string(in: 0..<4) == "2026", !buffer.visibleDebugLines.isEmpty { break }
            try await Task.sleep(for: .milliseconds(2))
        }
        XCTAssertTrue(buffer.rustEditor?.surface.editor === editor && editor.window === window)
        XCTAssertFalse(editor.replace(0..<0, in: opening, with: "obsolete"))
        let saved = editor.document.snapshot()
        XCTAssertTrue(saved.matchesText(source), "The first mounted editor must adopt the current source")
        let line = saved.lineCount - 2
        let tail = try XCTUnwrap(saved.line(line)).lowerBound
        XCTAssertTrue(buffer.revealDebugLine?(line) == true)
        XCTAssertTrue(editor.visibleSourceRows().contains { $0.line == line })
        XCTAssertTrue(window.makeFirstResponder(editor))
        let history = try XCTUnwrap(editor.undoManager)
        history.groupsByEvent = false
        editor.setCaret(tail)
        history.beginUndoGrouping()
        editor.insertText("!")
        history.endUndoGrouping()
        XCTAssertTrue(buffer.dirty)
        XCTAssertTrue(buffer.sourceRevision.isRetained)
        XCTAssertFalse(buffer.sourceRevision.hasMaterializedText)
        XCTAssertEqual(editor.document.snapshot().string(in: tail..<(tail + 1)), "!")
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(buffer.rustEditor?.surface.editor === editor && editor.window === window)
        XCTAssertFalse(buffer.sourceRevision.hasMaterializedText)
        buffer.base = "!" + source.dropFirst()
        XCTAssertTrue(buffer.dirty)
        buffer.base = source
        XCTAssertFalse(buffer.dirty)
        XCTAssertFalse(buffer.sourceRevision.hasMaterializedText)
    }

    @MainActor func testMountedRustWorkspaceBlazorWorkload() async throws {
        let environment = ProcessInfo.processInfo.environment
        let requested = environment["HICKORY_EDITOR_BENCH_REPETITIONS"]
        let origin = environment["HICKORY_EDITOR_BENCH_ORIGIN"]
        guard RustWorkspaceEditor.isEnabled, requested != nil || origin != nil else {
            throw XCTSkip("Enable the Rust workspace path and choose Blazor fixture copy counts or a fixture server.")
        }
        let root = (0..<4).reduce(URL(fileURLWithPath: #filePath)) { url, _ in url.deletingLastPathComponent() }
        let demo = try String(contentsOf: root.appendingPathComponent("examples/projects/blazor-todos/README.md"), encoding: .utf8)
        let clock = ContinuousClock()
        func ms(_ duration: Duration) -> Double {
            let parts = duration.components
            return Double(parts.seconds) * 1000 + Double(parts.attoseconds) / 1e15
        }
        let sizes = (requested ?? "").split(separator: ",").compactMap { Int($0) }.filter { $0 > 0 }
        if requested != nil { XCTAssertFalse(sizes.isEmpty, "Choose at least one positive workload size") }
        let tableHeader = "| Sample | Result |"
        let richSection = """
        ## Results 🧪

        The model has **a fitted coefficient** and a useful estimate of $x^2$.

        | Sample | Result |
        | --- | ---: |
        | café | 1.5 |

        $$
        x^2 + y^2
        $$

        """.replacingOccurrences(of: "\n", with: "\r\n")
            + String(repeating: "\r\n**Measured** prose repeats with Unicode Δ and ends at a known UTF-16 boundary.\r\n", count: 256)
        _ = NSApplication.shared

        func measure(_ name: String, source: String, rich: Bool = false,
                     workspaceFile: FileNode? = nil, engine: Engine? = nil,
                     reading: FileText? = nil, publishTo fixture: URL? = nil) async throws {
            let file = workspaceFile ?? FileNode(name: "README.md", path: "README.md", dir: false)
            let start = clock.now
            let buffer = DocumentBuffer(file: file, text: reading ?? FileText(path: file.path, content: source, hash: "fixture"))
            let debugger = engine.map { NativeDebugger(engine: $0) }
            let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: debugger))
            let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 650, height: 400), styleMask: [.titled], backing: .buffered, defer: false)
            window.contentView = host
            window.orderFront(nil)
            defer { window.orderOut(nil); window.contentView = nil }
            host.layoutSubtreeIfNeeded()
            host.displayIfNeeded()
            let firstPaint = start.duration(to: clock.now)
            let editor = try XCTUnwrap(buffer.rustEditor?.surface.editor)
            XCTAssertTrue(editor.window === window, "The first visible source belongs to the editable surface")
            for _ in 0..<500 where buffer.visibleDebugLines.isEmpty { try await Task.sleep(for: .milliseconds(2)) }
            let mounted = start.duration(to: clock.now)
            XCTAssertTrue(buffer.rustEditor?.surface.editor === editor)
            XCTAssertEqual(buffer.visibleDebugLines.first?.line, 0)
            let snapshot = editor.document.snapshot()
            XCTAssertTrue(editor.window === window)
            let firstLine = try XCTUnwrap(snapshot.line(0))
            XCTAssertEqual(snapshot.string(in: firstLine), (source as NSString).substring(to: firstLine.upperBound))
            var richTimings = ""
            if rich {
                let text = source as NSString
                let first = text.range(of: tableHeader).location
                let last = text.range(of: tableHeader, options: .backwards).location
                func grid(at offset: Int) -> NSView? {
                    editor.subviews.first { $0.identifier?.rawValue == "rust-table:\(offset)" }
                }
                func hostsSpreadsheet(_ view: NSView) -> Bool {
                    view is WKWebView || view.subviews.contains { hostsSpreadsheet($0) }
                }
                func waitForGrid(at offset: Int) async throws -> NSView {
                    for _ in 0..<1_000 {
                        if let grid = grid(at: offset) { return grid }
                        try await Task.sleep(for: .milliseconds(10))
                    }
                    return try XCTUnwrap(grid(at: offset), "\(name): no mounted grid at UTF-16 offset \(offset)")
                }
                let originalSelection = editor.sourceSelection
                let firstGrid = try await waitForGrid(at: first)
                let firstAttachment = start.duration(to: clock.now)
                if source.utf8.count > 1_000_000 {
                    XCTAssertFalse(exactUTF8(buffer.inlineMarkup.source, source), "The opening grid should precede the full index")
                    firstGrid.layoutSubtreeIfNeeded()
                    XCTAssertFalse(hostsSpreadsheet(firstGrid), "Opening cells use only the bounded prefix")
                }
                for _ in 0..<1_000 {
                    if exactUTF8(buffer.inlineMarkup.source, source) { break }
                    try await Task.sleep(for: .milliseconds(10))
                }
                XCTAssertTrue(exactUTF8(buffer.inlineMarkup.source, source))
                XCTAssertTrue(grid(at: first) === firstGrid)
                for _ in 0..<100 where !hostsSpreadsheet(firstGrid) {
                    firstGrid.layoutSubtreeIfNeeded()
                    try await Task.sleep(for: .milliseconds(10))
                }
                XCTAssertTrue(hostsSpreadsheet(firstGrid), "Exact indexing upgrades the existing grid in place")
                let fullScan = start.duration(to: clock.now)
                let lastLine = try XCTUnwrap(snapshot.line(at: last))
                let deepStart = clock.now
                XCTAssertTrue(editor.scroll(toLine: lastLine))
                host.displayIfNeeded()
                let lastGrid = try await waitForGrid(at: last)
                let deepAttachment = deepStart.duration(to: clock.now)
                if first != last {
                    XCTAssertNil(firstGrid.superview)
                    XCTAssertFalse(firstGrid === lastGrid)
                }
                XCTAssertEqual(editor.sourceSelection, originalSelection)
                XCTAssertTrue(exactUTF8(buffer.text, source))
                richTimings = ", first grid \(ms(firstAttachment)) ms, full scan \(ms(fullScan)) ms, deep grid \(ms(deepAttachment)) ms"
            }
            var jumps: [Double] = []
            for fraction in [0.25, 0.5, 0.75, 0.99] {
                let line = Int(Double(snapshot.lineCount - 1) * fraction)
                func reachedLine() -> Bool {
                    if buffer.visibleDebugLines.contains(where: { $0.line == line }) { return true }
                    // A merged prose paragraph has one gutter row. Verify
                    // its gutter and the requested source position separately.
                    guard rustParagraphWrappingEnabled,
                          exactUTF8(buffer.inlineMarkup.source, source),
                          let paragraph = buffer.inlineMarkup.proseParagraphs.first(where: { $0.contains(line) }),
                          buffer.visibleDebugLines.contains(where: { $0.line == paragraph.lowerBound }),
                          let target = snapshot.line(line) else { return false }
                    let rect = editor.firstRect(forCharacterRange: NSRange(location: target.lowerBound, length: 0), actualRange: nil)
                    let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
                    return !rect.isEmpty && viewport.intersects(rect)
                }
                let before = clock.now
                buffer.navigate?(fraction)
                let navigated = clock.now
                XCTAssertTrue(reachedLine(), "\(name): gutter must follow jump to line \(line + 1) before returning")
                host.displayIfNeeded()
                let painted = clock.now
                jumps.append(ms(before.duration(to: painted)))
                print("Rust workspace jump \(fraction): scroll and gutter \(ms(before.duration(to: navigated))) ms, display flush \(ms(navigated.duration(to: painted))) ms")
            }
            let markedStart = try XCTUnwrap(snapshot.line(snapshot.lineCount - 3)).lowerBound
            XCTAssertTrue(editor.setSelection(NSRange(location: markedStart, length: snapshot.length - markedStart)))
            let authoredHeight = editor.frame.height
            func displayMark(_ text: String) -> (update: Duration, paint: Duration) {
                let start = clock.now
                let length = text.utf16.count
                editor.setMarkedText(text, selectedRange: NSRange(location: length, length: 0),
                                     replacementRange: NSRange(location: NSNotFound, length: 0))
                let updated = clock.now
                host.displayIfNeeded()
                let painted = clock.now
                XCTAssertTrue(editor.isComposingText)
                let mark = NSRange(location: markedStart, length: length)
                XCTAssertEqual(editor.markedRange(), mark)
                XCTAssertEqual(editor.attributedSubstring(forProposedRange: mark, actualRange: nil)?.string, text)
                XCTAssertFalse(editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil).isEmpty)
                XCTAssertTrue(editor.document.snapshot().matches(snapshot))
                XCTAssertFalse(buffer.dirty)
                return (start.duration(to: updated), updated.duration(to: painted))
            }
            let initialMark = displayMark("候補\n組版")
            let nextCandidate = displayMark("組版\n候補候補")
            if !editor.wrapsSourceLines, snapshot.length > RustWorkspaceEditor.retainedDraftThreshold {
                XCTAssertEqual(editor.frame.height, authoredHeight,
                               "A one-row candidate shrink must keep the tall AppKit frame during composition")
            }
            editor.cancelOperation(nil)
            XCTAssertEqual(editor.frame.height, authoredHeight)
            XCTAssertTrue(exactUTF8(buffer.text, source))
            let history = try XCTUnwrap(editor.undoManager)
            history.groupsByEvent = false
            editor.setCaret(snapshot.length)
            history.beginUndoGrouping()
            let editStart = clock.now
            editor.insertText("!")
            let edited = editStart.duration(to: clock.now)
            history.endUndoGrouping()
            if snapshot.length > RustWorkspaceEditor.retainedDraftThreshold {
                XCTAssertFalse(buffer.sourceRevision.hasMaterializedText, "Typing should retain the Rust draft")
            }
            XCTAssertTrue(exactUTF8(buffer.text, source + "!"))
            XCTAssertTrue(buffer.dirty)
            XCTAssertTrue(buffer.undoSource?() == true)
            XCTAssertFalse(buffer.dirty)

            let authored = source as NSString
            let tail = max(0, authored.length - 256)..<authored.length
            let changed = try XCTUnwrap(tail.last(where: { (32...126).contains(authored.character(at: $0)) }))
            let replacement = authored.character(at: changed) == 33 ? "?" : "!"
            let expected = authored.replacingCharacters(in: NSRange(location: changed, length: 1), with: replacement)
            history.beginUndoGrouping()
            let replacementStart = clock.now
            XCTAssertTrue(editor.replace(changed..<(changed + 1), in: editor.document.snapshot(), with: replacement))
            let replaced = replacementStart.duration(to: clock.now)
            history.endUndoGrouping()
            if snapshot.length > RustWorkspaceEditor.retainedDraftThreshold {
                XCTAssertFalse(buffer.sourceRevision.hasMaterializedText, "A same-length edit should retain the Rust draft")
            }
            XCTAssertTrue(buffer.dirty)
            XCTAssertTrue(exactUTF8(buffer.text, expected))
            let undoStart = clock.now
            XCTAssertTrue(buffer.undoSource?() == true)
            let restored = undoStart.duration(to: clock.now)
            XCTAssertFalse(buffer.dirty)
            if snapshot.length > RustWorkspaceEditor.retainedDraftThreshold {
                XCTAssertFalse(buffer.sourceRevision.hasMaterializedText, "Undo should verify the baseline without flattening the draft")
            }
            XCTAssertTrue(exactUTF8(buffer.text, source))
            XCTAssertTrue(buffer.redoSource?() == true)
            XCTAssertTrue(exactUTF8(buffer.text, expected))
            print("Rust workspace \(name) \(source.utf8.count) bytes: first paint \(ms(firstPaint)) ms, mount and gutter \(ms(mounted)) ms, jump and gutter max \(jumps.max() ?? 0) ms, append \(ms(edited)) ms, same-length edit \(ms(replaced)) ms, undo \(ms(restored)) ms\(richTimings)")
            print("Rust workspace \(name) marked text: initial update \(ms(initialMark.update)) ms, paint \(ms(initialMark.paint)) ms, next candidate update \(ms(nextCandidate.update)) ms, paint \(ms(nextCandidate.paint)) ms")
            if let fixture, let engine {
                let priorGuard = try XCTUnwrap(buffer.savedGuard)
                let saveStart = clock.now
                await buffer.save(using: engine)
                let published = ms(saveStart.duration(to: clock.now))
                guard !buffer.dirty, buffer.error.isEmpty, let publishedGuard = buffer.savedGuard,
                      publishedGuard != priorGuard, exactUTF8(buffer.base, expected) else {
                    XCTFail("Guarded save did not publish the edited source: \(buffer.error)")
                    return
                }
                guard try Data(contentsOf: fixture, options: .mappedIfSafe) == Data(expected.utf8) else {
                    XCTFail("Guarded save left different bytes on disk")
                    return
                }
                // Confirm that an independent workspace session reads the same
                // bytes and physical guard after the publishing session returns.
                let reader = URLSession(configuration: .ephemeral)
                defer { reader.finishTasksAndInvalidate() }
                let readback = try await Engine(address: engine.origin.absoluteString, session: reader).file(file)
                guard exactUTF8(readback.content, expected), readback.save_guard == publishedGuard else {
                    XCTFail("Independent read did not confirm the published source and guard")
                    return
                }
                print("Rust workspace guarded save \(expected.utf8.count) bytes: \(published) ms, exact disk and server bytes")
                let workspace = Workspace()
                workspace.engine = try Engine(address: engine.origin.absoluteString, session: reader)
                workspace.sourceRootAddress = fixture.deletingLastPathComponent().resolvingSymlinksInPath().path
                workspace.buffers[file.path] = buffer
                workspace.layout.activate(file.path, in: "document-group")
                let model = workspace.sourceHistory
                await model.open(workspace)
                let entry = try XCTUnwrap(model.materialListing?.entries.first { $0.outcome == "published" }, model.notice)
                XCTAssertEqual(entry.before?.sha256, nativeSourceHash(source))
                XCTAssertEqual(entry.after.sha256, nativeSourceHash(expected))
                let retained = NSHostingView(rootView: SourceHistoryView(workspace: workspace))
                let popup = NSWindow(contentRect: NSRect(x: 100, y: 100, width: 560, height: 440),
                                     styleMask: [.titled], backing: .buffered, defer: false)
                popup.contentView = retained
                popup.orderFront(nil)
                defer { model.close(); popup.orderOut(nil); popup.contentView = nil }
                for side: SourceMaterialSide in [.before, .after] {
                    await model.chooseLarge(entry, side: side)
                    let first = try XCTUnwrap(model.materialPreview?.page, model.notice)
                    let next = try XCTUnwrap(first.next)
                    XCTAssertEqual(first.side, side)
                    XCTAssertEqual(first.offset, 0)
                    XCTAssertLessThanOrEqual(first.source.utf8.count, 16 * 1024)
                    await model.moveLargePage(forward: true)
                    let second = try XCTUnwrap(model.materialPreview?.page, model.notice)
                    XCTAssertEqual(second.offset, next)
                    let material = side == .before ? source : expected
                    XCTAssertEqual(Data((first.source + second.source).utf8), Data(material.utf8.prefix(second.next ?? material.utf8.count)))
                    retained.layoutSubtreeIfNeeded()
                    retained.displayIfNeeded()
                }
                XCTAssertTrue(exactUTF8(buffer.text, expected))
                XCTAssertFalse(buffer.dirty)
                print("Rust workspace Local History previewed both sides in verified UTF-8 pages")
            }
        }
        for copies in sizes {
            try await measure("Blazor × \(copies)", source: String(repeating: demo, count: copies))
            try await measure("rich CRLF × \(copies)", source: String(repeating: richSection, count: copies), rich: true)
        }
        if let origin {
            let fixture = try XCTUnwrap(environment["HICKORY_EDITOR_BENCH_FILE"])
            let url = URL(fileURLWithPath: fixture)
            let path = url.lastPathComponent
            let engine = try Engine(address: origin)
            let expected = try Data(contentsOf: url, options: .mappedIfSafe)
            let initialRead = clock.now
            let startup = try await engine.startupSource(path)
            let startupTime = ms(initialRead.duration(to: clock.now))
            XCTAssertEqual(Data(startup.content.utf8), expected)
            let tree = try await engine.files()
            let file = try XCTUnwrap(tree.tree.first { exactUTF8($0.path, path) })
            XCTAssertNotNil(file.doc_id)
            let guardedRead = clock.now
            let opened = try await engine.file(file)
            let guardedTime = ms(guardedRead.duration(to: clock.now))
            XCTAssertEqual(Data(opened.content.utf8), expected)
            XCTAssertNotNil(opened.save_guard)
            print("Rust workspace source fetch \(expected.count) bytes: startup \(startupTime) ms, guarded \(guardedTime) ms")
            let save = environment["HICKORY_EDITOR_BENCH_SAVE"] == "1"
            if save {
                let root = url.deletingLastPathComponent().resolvingSymlinksInPath()
                let marker = root.appendingPathComponent(".hickory-editor-bench-fixture")
                guard exactUTF8(root.path, startup.root_path),
                      try String(contentsOf: marker, encoding: .utf8) == "isolated save benchmark\n" else {
                    throw XCTSkip("Guarded Save timing requires an isolated, marked workspace copy.")
                }
            }
            try await measure("Blazor workspace source", source: opened.content, workspaceFile: file, engine: engine,
                              reading: opened, publishTo: save ? url : nil)
        }
    }
}
#endif
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Tests/ParityTests.swift"><ui:paste select="#simple-7d7b2a4b09-0"/><ui:paste select="#apple-markdown-font-tests"/><ui:paste select="#apple-native-mount-tests"/><ui:paste select="#apple-blazor-native-viewport-workload"/><ui:paste select="#apple-rust-workspace-witness"/></ui:file>

</ui:doc>
