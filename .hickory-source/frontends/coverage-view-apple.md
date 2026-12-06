<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Read runner results and coverage on apple

For maintainers changing workspace services independently of the editor renderer.

The existing menu opens a floating, replaceable tool surface. The editor remains mounted and retains its own selection, scroll and undo state. A native local-only web renderer delegates only fixed coverage operations to the connected engine; workspace replacement retires its replies. Source navigation opens unbound files without positional claims, and accepts a reported line only after matching its captured hash against available text. Selecting a report retains its record identity; source-line mark binding is a separate capability.

Selected records are read back by identity through the engine. A latest-selection ticket rejects obsolete replies, projection preserves mixed consequences and missing quantities, and the independent digest service binds only matching available text. Source edits retire marks synchronously at lookup; background hashing cannot rewrite the buffer. Both gutter and menu borrow this retained state.

A renderer and every selected report stay bound to their original engine session. Source navigation also retains the reader lifetime, the originating editor interaction, and the exact destination editor and edit intent across loading and hashing. A newer tab choice retires the opening while the destination bytes can still enter the cache. Closing the reader, swapping the engine or returning edited text to equal bytes cannot authorize a delayed position. A report closes after its current position is revealed or its explicitly unbound file opens.

The embedded panel can request source-only discovery after the initial case
list is visible. The bridge forwards that operation to the same fixed
coverage endpoint, so the native panel can receive source links and exact
case selection without holding up the initial list.

A Projects launch passes the provider’s coverage path and runner to the
embedded panel. The previous run remains available in history and cannot
redirect that launch. Dismissal clears the target so the ordinary workspace
command can use the focused editor again.

<ui:copy id="simple-coverage-apple">
import SwiftUI
import WebKit
import Observation
// Several engine values can share URLSession.shared. The original API origin
// remains part of coverage reply and reader ownership as well as the session.
func coverageEngineMatches(_ current:Engine?,_ original:Engine?)->Bool {
    guard let current,let original else{return false}
    return current.session === original.session && exactUTF8(current.origin.absoluteString,original.origin.absoluteString)
}
@MainActor @Observable final class SimpleCoverageState {
    let identity=UUID().uuidString
    var selected:String?;var notice=""
    var projectTarget: NativeProjectCoverageTarget?
    let digests=SourceDigests()
    private var record:CoverageProjectionRecord?
    private var projected:[String:[CoverageProjectedLine]]=[:]
    private var ticket=UUID()
    private var navigation = UUID()
    func retireNavigation() { navigation = UUID() }
    func beginNavigation() -> () -> Bool {
        retireNavigation()
        let intent = navigation
        return { [weak self] in self?.navigation == intent }
    }
    func stop(){retireNavigation();ticket=UUID();digests.stop();record=nil;projected=[:]}
    func select(_ id:String?,workspace:Workspace){
        retireNavigation()
        ticket=UUID();let read=ticket;selected=id;record=nil;projected=[:];notice=""
        guard let id,let engine=workspace.engine else{return}
        Task {do {let value:CoverageProjectionRecord=try await engine.request("POST","/api/tests/coverage",body:["action":"get","id":id])
            let rows=await Task.detached {coverageProjection(value)}.value
            guard workspace.coverage === self,coverageEngineMatches(workspace.engine,engine),ticket==read,value.id==id else{return};record=value;projected=rows
            for buffer in workspace.buffers.values {observe(buffer)}
        }catch{if workspace.coverage === self,coverageEngineMatches(workspace.engine,engine),ticket==read {notice=error.localizedDescription}}}
    }
    func observe(_ buffer:DocumentBuffer){guard projected[buffer.file.path] != nil else{return};digests.enqueue(buffer.file.path,source:buffer.sourceRevision,current:{[weak buffer] in buffer?.sourceRevision})}
    func rows(_ buffer:DocumentBuffer)->[CoverageProjectedLine]{
        guard let expected=record?.identity.source_hashes[buffer.file.path],digests.current(buffer.file.path,source:buffer.sourceRevision)==expected.lowercased() else{return []}
        return projected[buffer.file.path] ?? []
    }
}
extension DocumentBuffer {
    func coverageRows()->[CoverageProjectedLine]{coverageSource?.rows(self) ?? []}
    func readCoverageSource(){coverageSource?.observe(self)}
}
@MainActor extension Workspace {
    @discardableResult
    func navigateCoverage(_ value:[String:Any],state:SimpleCoverageState,isCurrent:@escaping ()->Bool={true},
                          navigation: (() -> Bool)? = nil) async throws -> Bool {
        let server=engine,epoch=sourceNavigationEpoch
        let alive={isCurrent() && self.coverage === state && coverageEngineMatches(self.engine,server) && self.sourceNavigationEpoch==epoch}
        guard alive(),let path=value["path"] as? String else {throw EngineError(message:"Workspace or coverage reader changed. Reopen coverage.")}
        if let run = value["runId"], (run as? String) != state.selected { return false }
        let currentNavigation = navigation ?? state.beginNavigation()
        guard currentNavigation() else { return false }
        let prepared = beginSourceNavigationPreparation()
        func find(_ files:[FileNode])->FileNode? {for file in files {if exactUTF8(file.path,path) {return file};if let child=find(file.children ?? []) {return child}};return nil}
        guard let file=buffers[path]?.file ?? find(rootFiles),!file.dir else {throw EngineError(message:"Source no longer listed. Refresh the workspace.")}
        let buffer: DocumentBuffer
        do { buffer = try await loadBuffer(file) }
        catch { if prepared(), currentNavigation() { throw error }; return false }
        guard prepared(), currentNavigation() else { return false }
        let source=buffer.text,identity=buffer.sourceEditIdentity,selection=buffer.selection
        guard alive(),buffers[path] === buffer else {throw EngineError(message:"Workspace or source editor changed. Reopen coverage.")}
        let sourceCurrent={currentNavigation() && alive() && self.buffers[path] === buffer && buffer.sourceEditIdentity==identity && exactUTF8(buffer.text,source) && buffer.selection==selection}
        if value["line"]==nil || value["line"] is NSNull || value["sourceHash"]==nil || value["sourceHash"] is NSNull {
            guard sourceCurrent() else{throw EngineError(message:"Source or coverage reader changed. Reopen coverage.")}
            let departed=currentSemanticLocation();showSource(path);if let arrived=currentSemanticLocation(){navigationTrail.record(from:departed,to:arrived)};showCoverage=false;return true
        }
        guard let line=sourceChangeInteger(value["line"]),let hash=value["sourceHash"] as? String else{throw EngineError(message:"Malformed coverage source position. Reopen the report.")}
        let actual=await Task.detached {nativeSourceHash(source)}.value
        guard prepared(), currentNavigation() else { return false }
        guard sourceCurrent(),actual==hash.lowercased(),line>0,line<=source.components(separatedBy:"\n").count else {throw EngineError(message:"Source changed or report position is unavailable. Refresh coverage before navigating.")}
        var revealed=false
        await openSemanticLocation(SemanticLocation(uri:languageURI(path),line:line-1,character:0),allowDirty:true,expectedSource:source,isCurrent:sourceCurrent,onRevealed:{revealed=true})
        guard currentNavigation() else { return false }
        guard alive(),buffers[path] === buffer,revealed else{throw EngineError(message:"Coverage source navigation did not complete. The report remains readable.")}
        showCoverage=false
        return true
    }
}
@MainActor final class CoverageWebCoordinator:NSObject,WKScriptMessageHandler,WKNavigationDelegate {
    weak var view:WKWebView?;let workspace:Workspace;let state:SimpleCoverageState;let engine:Engine?
    var allowedURL:URL?;var mounted=true;var ready=false;var active:Set<Int>=[]
    init(_ workspace:Workspace){self.workspace=workspace;state=workspace.coverage;engine=workspace.engine}
    var current:Bool {mounted && workspace.coverage === state && coverageEngineMatches(workspace.engine,engine)}
    func display() {
        guard ready, current else { return }
        let buffer = workspace.currentBuffer
        let project = state.projectTarget
        let path = project?.path ?? buffer?.file.path
        let language = project?.language ?? buffer?.file.language ?? "unsupported"
        let selected = project == nil ? state.selected : nil
        send("update", ["workspace": state.identity, "path": path as Any? ?? NSNull(),
                        "language": language, "selectedId": selected as Any? ?? NSNull()])
    }
    func send(_ method:String,_ value:Any){guard current,let data=try? JSONSerialization.data(withJSONObject:value,options:[.fragmentsAllowed]),let json=String(data:data,encoding:.utf8) else{return};view?.evaluateJavaScript("globalThis.hickoryCoverage?."+method+"("+json+")",completionHandler:nil)}
    func reply(_ id:Int,_ result:Any,_ error:String?){guard current,let data=try? JSONSerialization.data(withJSONObject:[id,result,error as Any? ?? NSNull()]),let json=String(data:data,encoding:.utf8) else{return};view?.evaluateJavaScript("globalThis.hickoryCoverage?.reply(..."+json+")",completionHandler:nil)}
    func userContentController(_ controller:WKUserContentController,didReceive message:WKScriptMessage){
        guard current,message.frameInfo.isMainFrame,message.frameInfo.request.url==allowedURL,let event=message.body as? [String:Any],let kind=event["kind"] as? String else{return}
        if kind=="ready" {ready=true;display();return}
        guard event["workspace"] as? String==state.identity else{return}
        if kind=="close" {mounted=false;workspace.showCoverage=false;workspace.currentBuffer?.focusSource?();return}
        if kind=="select" {state.select(event["id"] as? String,workspace:workspace);return}
        if kind=="retire-navigation" {state.retireNavigation();return}
        guard let id=sourceChangeInteger(event["id"]),id>0,!active.contains(id),active.count<64 else{return};active.insert(id)
        let navigation = kind == "navigate" ? state.beginNavigation() : nil
        Task {[weak self] in guard let self else{return};defer{active.remove(id)}
            do {guard current else{return}
                if kind=="api",let body=event["body"] as? [String:Any],let action=body["action"] as? String,["list","get","locations","inspect","discover","discover-source","run","run-discovered","rerun-failed","rerun-case","manual-start","browser-checkpoint","checkpoint","stop","import","compare","annotate"].contains(action),let engine {
                    let result:NativeTableJSON=try await engine.request("POST","/api/tests/coverage",body:body);reply(id,result.object,nil)
                }else if kind=="navigate",let location=event["location"] as? [String:Any] {
                    let revealed=try await workspace.navigateCoverage(location,state:state,isCurrent:{[weak self] in self?.current==true},navigation:navigation)
                    reply(id,revealed,nil)
                }
                else {throw EngineError(message:"Unsupported coverage request. Reopen the tool.")}
            }catch {reply(id,NSNull(),error.localizedDescription)}
        }
    }
    func webView(_ webView:WKWebView,decidePolicyFor navigationAction:WKNavigationAction,decisionHandler:@escaping(WKNavigationActionPolicy)->Void){decisionHandler(navigationAction.targetFrame?.isMainFrame != false && navigationAction.request.url==allowedURL ? .allow:.cancel)}
    func webViewWebContentProcessDidTerminate(_ webView:WKWebView){ready=false;state.notice="Coverage renderer stopped. Close and reopen it; source remains available."}
    func destroy(){mounted=false;view?.configuration.userContentController.removeScriptMessageHandler(forName:"coverage");view?.stopLoading();view?.navigationDelegate=nil;view=nil}
}
@MainActor func coverageWebView(_ coordinator:CoverageWebCoordinator)->WKWebView {
    let configuration=WKWebViewConfiguration();configuration.websiteDataStore = .nonPersistent();configuration.userContentController.add(coordinator,name:"coverage")
    let view=WKWebView(frame:.zero,configuration:configuration);coordinator.view=view;view.navigationDelegate=coordinator
    if let file=simpleResource("coverage",withExtension:"html"){coordinator.allowedURL=file;view.loadFileURL(file,allowingReadAccessTo:file.deletingLastPathComponent())}
    else{coordinator.state.notice="Coverage assets unavailable. Rebuild the app's local resources."};return view
}
#if os(macOS)
private struct CoverageWeb: NSViewRepresentable {
    var workspace:Workspace
    func makeCoordinator()->CoverageWebCoordinator {CoverageWebCoordinator(workspace)}
    func makeNSView(context:Context)->WKWebView {coverageWebView(context.coordinator)}
    func updateNSView(_ view:WKWebView,context:Context){}
    static func dismantleNSView(_ view:WKWebView,coordinator:CoverageWebCoordinator){coordinator.destroy()}
}
#else
private struct CoverageWeb:UIViewRepresentable {
    var workspace:Workspace
    func makeCoordinator()->CoverageWebCoordinator {CoverageWebCoordinator(workspace)}
    func makeUIView(context:Context)->WKWebView {coverageWebView(context.coordinator)}
    func updateUIView(_ view:WKWebView,context:Context){}
    static func dismantleUIView(_ view:WKWebView,coordinator:CoverageWebCoordinator){coordinator.destroy()}
}
#endif
struct SimpleCoverageView:View {
    var workspace:Workspace
    var body:some View {VStack {if !workspace.coverage.notice.isEmpty {Text(workspace.coverage.notice).font(.caption)};CoverageWeb(workspace:workspace)}.frame(minWidth:320,idealWidth:740,maxWidth:900,minHeight:240,idealHeight:640,maxHeight:800)}
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/CoverageView.swift"><ui:paste select="#simple-coverage-apple"/></ui:file>
## Load the real bundled renderer

This focused WebKit witness loads the packaged shared renderer, waits for its actual dialog, rejects messages for another workspace and retires a replaced host. Its source buffer retains unsaved bytes and selection. This is transport/rendering evidence, not native pointer or IME acceptance or a collector execution.

Mount the actual AppKit workspace with the repo's Python context protocol
fixture. Read each selected metric from its bound source buffer, preserve the
attached editor identity, and submit a review through its workspace window.
The reference fixtures and retained test receipt come from Hickory. The
recorded goal and decision texts are controlled evaluation inputs.

<ui:copy id="simple-coverage-webkit-witness">
import XCTest
import SwiftUI
import WebKit
#if os(macOS)
import AppKit
#endif
@testable import HickorySimple
@MainActor final class CoverageViewTests:XCTestCase {
    func testLateReportSourceReadKeepsNewerEditorAndCanBeRetried() async throws {
        for kind in ["coverage", "unbound", "test", "report-choice"] {
            let arrived = expectation(description: "\(kind) destination read")
            let gate = DispatchSemaphore(value: 0)
            ResponseProtocol.status = 200
            ResponseProtocol.responsesByPath = [:]
            ResponseProtocol.response = Data(#"{"path":"target.txt","content":"first\nsecond\n","hash":"target"}"#.utf8)
            ResponseProtocol.beforeResponse = { request in
                guard request.url?.path == "/api/file" else { return }
                arrived.fulfill()
                _ = gate.wait(timeout: .now() + 5)
            }
            let config = URLSessionConfiguration.ephemeral
            config.protocolClasses = [ResponseProtocol.self]
            let session = URLSession(configuration: config)
            let workspace = Workspace()
            workspace.engine = try Engine(address: "http://fixture.invalid", session: session)
            defer {
                gate.signal()
                ResponseProtocol.beforeResponse = nil
                workspace.buffers.values.forEach { $0.language?.close() }
                session.invalidateAndCancel()
            }

            let draft = FileNode(name: "draft.txt", path: "draft.txt", dir: false)
            let target = FileNode(name: "target.txt", path: "target.txt", dir: false)
            let retained = DocumentBuffer(file: draft, text: FileText(path: draft.path, content: "saved", hash: "saved"))
            retained.text = "unsaved draft"
            retained.selection = NSRange(location: 2, length: 3)
            workspace.buffers[draft.path] = retained
            workspace.rootFiles = [draft, target]
            if kind == "report-choice" { workspace.showSource(draft.path) } else { workspace.showUtility(.agent) }
            workspace.showTests = kind == "test"
            workspace.showCoverage = kind != "test"

            let hash = nativeSourceHash("first\nsecond\n")
            func navigate() async throws -> Bool? {
                if kind == "test" {
                    await workspace.navigateTestPoint(TestSourcePoint(path: target.path, line: 2, character: 0, hash: hash))
                    return nil
                } else {
                    let point: [String: Any] = kind == "unbound" ? ["path": target.path] : ["path": target.path, "line": 2, "sourceHash": hash]
                    return try await workspace.navigateCoverage(point, state: workspace.coverage)
                }
            }
            let pending = Task { try await navigate() }
            await fulfillment(of: [arrived], timeout: 3)
            if kind == "report-choice" { workspace.coverage.retireNavigation() } else { workspace.showSource(draft.path) }
            if kind == "test" {
                workspace.showTests = false
                workspace.showTests = true
            }
            gate.signal()
            let retired = try await pending.value
            if kind != "test" { XCTAssertEqual(retired, false, kind) }

            XCTAssertTrue(workspace.currentBuffer === retained, kind)
            XCTAssertEqual(retained.text, "unsaved draft", kind)
            XCTAssertEqual(retained.selection, NSRange(location: 2, length: 3), kind)
            XCTAssertFalse(workspace.layout.groups().contains { $0.tabs.containsTab(nativeSourceTab(target.path)) }, kind)
            XCTAssertEqual(workspace.showTests, kind == "test", kind)
            XCTAssertEqual(workspace.showCoverage, kind != "test", kind)
            let cached = try XCTUnwrap(workspace.buffers[target.path])
            var selected: NSRange?
            cached.selectSourceRange = { range, _ in selected = range; return true }
            let fresh = try await navigate()
            if kind != "test" { XCTAssertEqual(fresh, true, kind) }
            XCTAssertTrue(workspace.currentBuffer === cached, kind)
            XCTAssertEqual(selected, kind == "unbound" ? nil : NSRange(location: 6, length: 0), kind)
            XCTAssertFalse(workspace.showTests, kind)
            XCTAssertFalse(workspace.showCoverage, kind)
        }
    }

    func testCoverageNavigationRetiresClosedForeignAndEqualByteReplies()async throws {
        for mode in ["closed","engine","owner","undo","selection","fraction","boolean","success","unbound"] {
            let w=Workspace(),engine=try Engine(address:"http://127.0.0.1:1"),f=FileNode(name:"literal %?#.py",path:"literal %?#.py",dir:false),source="first\nsecond\n",b=DocumentBuffer(file:FileNode(name:"literal %?#.py",path:"literal %?#.py",dir:false),text:FileText(path:"literal %?#.py",content:"first\nsecond\n",hash:"base"))
            w.engine=engine;w.buffers[f.path]=b;w.showSource(f.path);w.showCoverage=true;b.selection=NSRange(location:2,length:0);b.selectSourceRange={range,text in guard exactUTF8(text,b.text) else{return false};b.selection=range;return true}
            let state=w.coverage;var calls=0;var location:[String:Any]=["path":f.path,"line":2,"sourceHash":nativeSourceHash(source)]
            if mode=="fraction"{location["line"]=1.5};if mode=="boolean"{location["line"]=true};if mode=="unbound"{location["line"]=NSNull();location["sourceHash"]=NSNull()}
            let current:()->Bool={calls+=1;if mode=="closed"&&calls>=2{return false};if mode=="engine"&&calls==2{w.engine=try! Engine(address:"http://127.0.0.1:2")};if calls==3{if mode=="undo"{b.text="later";b.text=source};if mode=="selection"{b.selection=NSRange(location:1,length:0)};if mode=="owner"{w.buffers[f.path]=DocumentBuffer(file:f,text:FileText(path:f.path,content:source,hash:"base"))}};return true}
            do{try await w.navigateCoverage(location,state:state,isCurrent:current);XCTAssertTrue(mode=="success"||mode=="unbound",mode)}catch{XCTAssertFalse(mode=="success"||mode=="unbound","\(mode): \(error)")}
            if mode=="success"{XCTAssertEqual(b.selection,NSRange(location:6,length:0));XCTAssertFalse(w.showCoverage)}else if mode=="unbound"{XCTAssertEqual(b.selection,NSRange(location:2,length:0));XCTAssertFalse(w.showCoverage)}else{XCTAssertTrue(w.showCoverage,mode)}
            XCTAssertEqual(b.text,source);XCTAssertEqual(b.base,source)
        }
    }

    #if os(macOS)
    func testHickoryContextCoverageBindsToMountedAppKitEditor() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_APPKIT_SPECIFICATION_ORIGIN"],
              let root = environment["HICKORY_APPKIT_SPECIFICATION_WORKSPACE"] else {
            throw XCTSkip("Use the owned Hickory context-protocol evaluation workspace.")
        }
        let directory = URL(fileURLWithPath: root, isDirectory: true).resolvingSymlinksInPath()
        let requirement = directory.appendingPathComponent("evaluation/independent-requirement.txt")
        let original = "Require the Python worker to pass the shared fixtures for UTF-8 conversion and frame admission.\n"
        guard try String(contentsOf: requirement, encoding: .utf8) == original else {
            throw EngineError(message: "The owned Hickory requirement fixture does not match.")
        }

        _ = NSApplication.shared
        let workspace = Workspace(exclusiveWindow: true)
        workspace.address = origin
        let code = "apps/agent/src/hickory_agent_worker/context_protocol.py"
        guard await workspace.connect(opening: code), let mounted = workspace.sourceRootAddress,
              URL(fileURLWithPath: mounted, isDirectory: true).resolvingSymlinksInPath().path == directory.path else {
            throw EngineError(message: "The Hickory evaluation workspace did not mount: " + workspace.status)
        }
        let engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.buffers[code])
        let source = buffer.text
        let host = NSHostingView(rootView: WorkspaceView(workspace: workspace))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 970, height: 720), styleMask: [.titled],
                              backing: .buffered, defer: false)
        window.contentView = host
        window.makeKeyAndOrderFront(nil)
        defer {
            try? original.write(to: requirement, atomically: true, encoding: .utf8)
            workspace.debugger?.close()
            workspace.editorRecovery.close()
            workspace.sourceTestIndex?.stop()
            for value in workspace.buffers.values { value.language?.close() }
            window.orderOut(nil)
            window.contentView = nil
        }

        func wait(_ failure: String, until condition: () -> Bool) async throws {
            for _ in 0..<400 {
                host.layoutSubtreeIfNeeded()
                if condition() { return }
                try await Task.sleep(for: .milliseconds(25))
            }
            throw EngineError(message: failure)
        }
        try await wait("AppKit source did not attach") { buffer.sourceEditorState?()?.attached == true }
        let identity = try XCTUnwrap(buffer.sourceEditorState?()?.identity)
        let selection = buffer.selection
        let viewport = buffer.captureRecoveryViewport?()
        let frame = host.bounds

        func shows(_ statuses: [String: String]) -> Bool {
            statuses.allSatisfy { id, status in
                buffer.currentSpecificationPassages.contains { $0.entry == id && $0.status == status }
            }
        }
        workspace.specificationMeasure = .specification
        try await wait("AppKit did not distinguish implemented behavior and established justification") {
            shows(["exploratory-behavior": "uncovered", "parity-behavior": "covered"])
        }
        workspace.specificationMeasure = .verification
        try await wait("AppKit did not bind the retained context test to both passages") {
            shows(["exploratory-behavior": "covered", "parity-behavior": "covered", "unexplained-behavior": "uncovered"])
        }
        workspace.specificationMeasure = .provenance
        try await wait("AppKit did not retain unknown provenance alongside verified evidence") {
            shows(["exploratory-behavior": "covered", "parity-behavior": "unknown", "unexplained-behavior": "unknown"])
        }

        let blame: NativeRecordedAuthorshipResponse = try await engine.request("GET", "/api/blame", query: [
            URLQueryItem(name: "path", value: code),
            URLQueryItem(name: "recorded_only", value: "true"),
            URLQueryItem(name: "instruction_trace", value: "true"),
        ])
        let trace = try XCTUnwrap(blame.authorship?.instruction_trace?.first(where: { !$0.ambiguous }))
        let originPrompt = try XCTUnwrap(trace.originating_goal)
        let immediate = try XCTUnwrap(trace.immediate_prompt)
        let twoGoals = [(originPrompt, "Exploratory"), (immediate, "Constrained")]
        struct Goal: Decodable { let specificity: String }
        for (prompt, expected) in twoGoals {
            let result: Goal = try await engine.request("POST", "/api/goal-specificity", body: ["prompt": prompt.wire])
            XCTAssertEqual(result.specificity, expected)
        }

        let graph: NativeSpecificationCoverage = try await engine.request("GET", "/api/specification-coverage",
                                                                          query: [URLQueryItem(name: "path", value: code)])
        let decision = try XCTUnwrap(graph.decisions?.first)
        XCTAssertTrue(decision.eligible)
        workspace.specificationMeasure = .review
        let id = UUID().uuidString
        try await workspace.recordCoverageDecision([
            "expected_head": decision.head as Any? ?? NSNull(),
            "change": ["request_id": id, "decision": decision.id, "fingerprint": decision.fingerprint,
                       "action": "approve", "rationale": "Keep the versioned context fixtures as the compatibility check.",
                       "revision": NSNull()],
        ], request: id)
        try await wait("AppKit did not attach the current approval") { shows([decision.id: "covered"]) }
        let revised = original.replacingOccurrences(of: "the Python worker", with: "both the Python and Rust workers")
        try revised.write(to: requirement, atomically: true, encoding: .utf8)
        try await wait("AppKit did not retire the changed review") { shows([decision.id: "unknown"]) }
        XCTAssertEqual(buffer.text, source)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(buffer.selection, selection)
        XCTAssertEqual(buffer.captureRecoveryViewport?(), viewport)
        XCTAssertEqual(host.bounds, frame)
    }

    func testLiveOwnedCollectorSurfaceResultsRerunAndSourceGuards()async throws {
        guard let origin=ProcessInfo.processInfo.environment["HICKORY_COLLECTOR_ORIGIN"],let root=ProcessInfo.processInfo.environment["HICKORY_COLLECTOR_WORKSPACE"] else{throw XCTSkip("Use the maintained owned collector-host fixture.")}
        let directory=URL(fileURLWithPath:root);guard try String(contentsOf:directory.appendingPathComponent(".hickory-collector-fixture"),encoding:.utf8)=="owned-collector-v1\n" else{throw EngineError(message:"An owned disposable collector workspace is required.")}
        _ = NSApplication.shared;NSApp.setActivationPolicy(.regular);let engine=try Engine(address:origin),w=Workspace();w.engine=engine;let listing=try await engine.files();w.rootFiles=listing.tree;w.sourceRootAddress=listing.root_path;w.sourceWorkspaceID=listing.workspace_id
        let file=try XCTUnwrap(w.rootFiles.first{exactUTF8($0.path,"app.py")}),buffer=try await w.loadBuffer(file),source=buffer.text;w.showSource(file.path)
        let host=NSHostingView(rootView:WorkspaceView(workspace:w)),window=NSWindow(contentRect:NSRect(x:0,y:0,width:1000,height:740),styleMask:[.titled],backing:.buffered,defer:false);window.contentView=host;window.makeKeyAndOrderFront(nil);host.layoutSubtreeIfNeeded()
        defer{w.showCoverage=false;for item in w.buffers.values{item.language?.close()};w.coverage.stop();w.sourceTestIndex?.stop();window.orderOut(nil);window.contentView=nil}
        func settle(_ message:String,_ condition:()->Bool)async throws{for _ in 0..<1200{if condition(){return};try await Task.sleep(for:.milliseconds(50))};throw EngineError(message:message)}
        func native(_ view:NSView)->NSTextView?{if let value=view as? NSTextView{return value};return view.subviews.lazy.compactMap{native($0)}.first}
        try await settle("Native source did not mount"){buffer.sourceEditorState?()?.attached==true};let editor=try XCTUnwrap(native(host)),manager=try XCTUnwrap(editor.undoManager),identity=try XCTUnwrap(buffer.sourceEditorState?()).identity,scroll=try XCTUnwrap(editor.enclosingScrollView),geometry=scroll.convert(scroll.bounds,to:host)
        editor.setSelectedRange(NSRange(location:editor.string.utf16.count,length:0));editor.insertText("# retained redo\n",replacementRange:editor.selectedRange());manager.undo();XCTAssertEqual(buffer.text,source);XCTAssertTrue(manager.canRedo)
        func findWeb(_ view:NSView)->WKWebView?{if let web=view as? WKWebView,web.url?.lastPathComponent=="coverage.html"{return web};return view.subviews.lazy.compactMap{findWeb($0)}.first}
        func web()async throws->WKWebView{var found:WKWebView?;try await settle("Local coverage renderer did not mount"){found=NSApp.windows.filter{$0.isVisible}.compactMap{$0.contentView}.lazy.compactMap{findWeb($0)}.first;return found != nil};return try XCTUnwrap(found)}
        func text(_ web:WKWebView)async throws->String{(try await web.evaluateJavaScript("document.body.innerText")) as? String ?? ""}
        func awaitText(_ web:WKWebView,_ expected:String)async throws{for _ in 0..<1200{if (try? await text(web))?.contains(expected)==true{return};try await Task.sleep(for:.milliseconds(50))};throw EngineError(message:"Coverage surface did not show \(expected)")}
        func js(_ value:String)throws->String{String(data:try JSONSerialization.data(withJSONObject:value,options:.fragmentsAllowed),encoding:.utf8)!}
        func click(_ web:WKWebView,_ label:String)async throws{let quoted=try js(label);_ = try await web.evaluateJavaScript("(()=>{const button=[...document.querySelectorAll('button')].find(node=>node.textContent.trim()==="+quoted+");if(!button||button.disabled)throw Error('Control unavailable: '+"+quoted+");button.click();return true})()")}
        func runID(_ web:WKWebView)async throws->String{let value=try await web.evaluateJavaScript("document.querySelector('.coverage-columns main>p code')?.textContent");return try XCTUnwrap(value as? String)}
        try XCTUnwrap(w.commands().first{$0.id=="workspace.coverage"}).run();let firstWeb=try await web();try await awaitText(firstWeb,"Discover runner cases");try await click(firstWeb,"Discover runner cases");try await awaitText(firstWeb,"discovered · test_app.py::test_positive");try await awaitText(firstWeb,"discovered · test_app.py::test_negative");XCTAssertFalse(FileManager.default.fileExists(atPath:directory.appendingPathComponent(".hick-cache/executions").path))
        try await click(firstWeb,"Run saved project with coverage");try await awaitText(firstWeb,"automated · failed · current source");try await awaitText(firstWeb,"executable lines covered");let first=try await runID(firstWeb);XCTAssertEqual(first.count,32);try await awaitText(firstWeb,"passed · test_app.py::test_positive");try await awaitText(firstWeb,"failed · test_app.py::test_negative")
        XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.sourceEditorState?()?.identity,identity);XCTAssertEqual(scroll.convert(scroll.bounds,to:host),geometry);try await settle("Real coverage marks did not bind"){!buffer.coverageRows().isEmpty}
        try await click(firstWeb,"Rerun failed tests from selected run");for _ in 0..<1200{if let id=try? await runID(firstWeb),id != first{break};try await Task.sleep(for:.milliseconds(50))};try await awaitText(firstWeb,"automated · failed · current source");let second=try await runID(firstWeb);XCTAssertNotEqual(first,second);try await awaitText(firstWeb,"failed · test_app.py::test_negative");let rerunText=try await text(firstWeb);XCTAssertFalse(rerunText.contains("passed · test_app.py::test_positive"))
        let firstJSON=try js(first);_ = try await firstWeb.evaluateJavaScript("(()=>{const button=[...document.querySelectorAll('.coverage-run')].find(node=>node.textContent.includes("+firstJSON+"));if(!button)throw Error('Original run missing');button.click();return true})()");try await awaitText(firstWeb,"passed · test_app.py::test_positive");let historyText=try await text(firstWeb);XCTAssertTrue(historyText.contains(second))
        try await click(firstWeb,"Close");try await settle("Coverage did not close"){!w.showCoverage};XCTAssertEqual(buffer.sourceEditorState?()?.identity,identity);manager.redo();XCTAssertTrue(buffer.text.contains("retained redo"));manager.undo();XCTAssertEqual(buffer.text,source)
        editor.setSelectedRange(NSRange(location:editor.string.utf16.count,length:0));editor.insertText("# unsaved after measurement\n",replacementRange:editor.selectedRange());let draft=buffer.text,selection=buffer.selection;XCTAssertTrue(buffer.coverageRows().isEmpty)
        try XCTUnwrap(w.commands().first{$0.id=="workspace.coverage"}).run();let staleWeb=try await web();try await awaitText(staleWeb,"executable lines covered");try await click(staleWeb,"app.py");try await awaitText(staleWeb,"Source changed");XCTAssertEqual(buffer.text,draft);XCTAssertEqual(buffer.selection,selection);XCTAssertEqual(buffer.sourceEditorState?()?.identity,identity);XCTAssertEqual(scroll.convert(scroll.bounds,to:host),geometry)
        XCTAssertEqual(try String(contentsOf:directory.appendingPathComponent("app.py"),encoding:.utf8),source)
    }
    func testBundledCoverageSurfaceUsesWorkspaceBoundNativeMessages()throws {
        let workspace=Workspace(),state=workspace.coverage
        workspace.engine = try Engine(address: "http://127.0.0.1:1")
        let source="let value = 1\n",file=FileNode(name:"draft.swift",path:"draft.swift",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:nativeSourceHash(source)))
        workspace.buffers[file.path]=buffer;buffer.text+="// unsaved\n";buffer.selection=NSRange(location:4,length:2)
        let coordinator=CoverageWebCoordinator(workspace),view=coverageWebView(coordinator)
        let window=NSWindow(contentRect:NSRect(x:0,y:0,width:740,height:640),styleMask:[.titled],backing:.buffered,defer:false);window.contentView=view
        defer{coordinator.destroy();window.orderOut(nil)}
        func pump(_ condition:()->Bool){let deadline=Date().addingTimeInterval(15);while !condition()&&Date()<deadline{RunLoop.current.run(until:Date().addingTimeInterval(0.02))}}
        func evaluate(_ script:String)throws->Any?{var result:Result<Any?,Error>?;view.evaluateJavaScript(script){value,error in result=error.map(Result.failure) ?? .success(value)};pump{result != nil};return try XCTUnwrap(result).get()}
        pump{coordinator.ready}
        if !coordinator.ready {
            let state = try? evaluate("JSON.stringify({href:location.href,ready:document.readyState,bridge:typeof globalThis.hickoryCoverage})")
            XCTFail("Bundled coverage renderer did not become ready in WebKit: \(String(describing: state))")
        }
        guard coordinator.ready else{return}
        var rendered=false;pump{rendered=(try? evaluate("!!document.querySelector('[aria-label=\"Tests and code coverage\"]')")) as? Bool ?? false;return rendered};XCTAssertTrue(rendered)
        _ = try evaluate("webkit.messageHandlers.coverage.postMessage({kind:'select',workspace:'obsolete',id:'old'});null")
        RunLoop.current.run(until:Date().addingTimeInterval(0.05));XCTAssertNil(state.selected)
        let identity=String(data:try JSONSerialization.data(withJSONObject:state.identity,options:[.fragmentsAllowed]),encoding:.utf8)!
        _ = try evaluate("webkit.messageHandlers.coverage.postMessage({kind:'select',workspace:\(identity),id:'chosen'});null");pump{state.selected=="chosen"};XCTAssertEqual(state.selected,"chosen")
        workspace.coverage=SimpleCoverageState()
        _ = try evaluate("webkit.messageHandlers.coverage.postMessage({kind:'select',workspace:\(identity),id:'late'});null")
        RunLoop.current.run(until:Date().addingTimeInterval(0.05));XCTAssertEqual(state.selected,"chosen");XCTAssertNil(workspace.coverage.selected)
        XCTAssertTrue(exactUTF8(buffer.text,source+"// unsaved\n"));XCTAssertTrue(buffer.dirty);XCTAssertEqual(buffer.selection,NSRange(location:4,length:2))
    }
    #endif
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/CoverageViewTests.swift"><ui:paste select="#simple-coverage-webkit-witness"/></ui:file>
## Bind captured measurements to available text

This native service witness reads a measured-record fixture through the real engine client, binds two mixed generated consequences to their authored owner, and checks that a normalization-only edit immediately removes the mark. A digest of the changed source cannot revive it; restoring exact bytes can. Clearing the selection also retires the observation. It validates binding and revision safety, not a collector execution or device pointer interaction.

<ui:copy id="coverage-source-binding-apple-witness">
import XCTest
@testable import HickorySimple
@MainActor final class CoverageBindingTests:XCTestCase {
    func testMixedOwnerMarksRetireImmediatelyAfterExactByteEdit() async throws {
        let source="// é\nvalue\n",path="owner.swift",hash=nativeSourceHash(source)
        let record:[String:Any]=["id":"measured","source_changed_during_run":false,"identity":["source_hashes":[path:hash,"generated.swift":String(repeating:"a",count:64)]],"evidence":["report":["files":["generated.swift":["line_counts":false,"lines":["1":1,"2":0]]]]],"mappings":["generated.swift":["1":["path":path,"line":2],"2":["path":path,"line":2]]]]
        let configuration=URLSessionConfiguration.ephemeral;configuration.protocolClasses=[ResponseProtocol.self]
        ResponseProtocol.status=200;ResponseProtocol.responsesByPath=[:];ResponseProtocol.beforeResponse=nil;ResponseProtocol.response=try JSONSerialization.data(withJSONObject:record)
        let session=URLSession(configuration:configuration);defer{session.invalidateAndCancel()}
        let workspace=Workspace();workspace.engine=try Engine(address:"http://coverage.test",session:session)
        let buffer=DocumentBuffer(file:FileNode(name:path,path:path,dir:false),text:FileText(path:path,content:source,hash:hash));buffer.coverageSource=workspace.coverage;workspace.buffers[path]=buffer
        let state=workspace.coverage;defer{state.stop()};state.select("measured",workspace:workspace)
        func wait(_ condition:()->Bool)async {let end=Date().addingTimeInterval(2);while !condition()&&Date()<end{try? await Task.sleep(for:.milliseconds(2))}}
        await wait{!buffer.coverageRows().isEmpty};let row=try XCTUnwrap(buffer.coverageRows().first)
        XCTAssertEqual(row.line,1);XCTAssertEqual(row.state,"mixed");XCTAssertNil(row.count);XCTAssertEqual(row.origins.count,2)
        buffer.text="// e\u{301}\nvalue\n";XCTAssertTrue(buffer.dirty);XCTAssertTrue(buffer.coverageRows().isEmpty)
        buffer.readCoverageSource();await wait{state.digests.current(path,source:buffer.text) != nil};XCTAssertTrue(buffer.coverageRows().isEmpty)
        buffer.text=source;buffer.readCoverageSource();await wait{!buffer.coverageRows().isEmpty};XCTAssertEqual(buffer.coverageRows().first?.state,"mixed")
        state.select(nil,workspace:workspace);XCTAssertTrue(buffer.coverageRows().isEmpty)
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/CoverageBindingTests.swift"><ui:paste select="#coverage-source-binding-apple-witness"/></ui:file>
</ui:doc>
