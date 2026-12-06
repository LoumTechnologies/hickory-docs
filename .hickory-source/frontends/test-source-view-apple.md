<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Open source tests without moving code on apple

For maintainers changing test interaction independently of parsing and execution.

Retain the observation and test-run identities independently of visibility. A framework choice suspends the original preparation in the existing floating test surface. Closing the surface retires the choice, and a second provider plan must confirm the exact selected framework before launch. Refresh is read-only. A request ticket and current source snapshot reject obsolete responses; another read cannot install facts after source or workspace replacement.

<ui:copy id="source-test-view-apple-0">
import SwiftUI
import Observation
@MainActor @Observable final class TestSourcesModel {
    let identity=UUID().uuidString
    var entry="";var query="";var page=0;var reading=false;var running=false;var notice=""
    var observation:(TestSourceSnapshot,SourceTestScan)?
    struct Run:Identifiable {var id:String;var name:String;var scope:String;var state:String;var exit:Int?;var output="";var sourceHash:String;var fingerprint:String;var contributors:[String:String];var targetFramework:String?=nil}
    struct DebugRun:Identifiable {var id:String;var name:String;var selection:String;var sourceHash:String;var fingerprint:String;var contributors:[String:String];var state="runtime admitted";var exit:Int?=nil;var targetFramework:String?=nil}
    var frameworkChoices:[String]=[]
    var frameworkAction="Debug"
    private var frameworkSelection:CheckedContinuation<String?,Never>?
    func chooseFramework(_ value:String?) {
        let pending=frameworkSelection;frameworkSelection=nil;frameworkChoices=[]
        pending?.resume(returning:value)
    }
    var debugRuns:[DebugRun]=[];var preparingDebug=false;private var debugTicket=UUID();private var debugSource:UUID?
    var runs:[Run]=[];var selected:String?;private var ticket=UUID();private var outputTickets:[String:UUID]=[:]
    func snapshot(_ workspace:Workspace)->TestSourceSnapshot? {
        guard let buffer=workspace.currentBuffer,let engine=workspace.engine else {return nil}
        let entry=entry.trimmingCharacters(in:.whitespacesAndNewlines)
        let sources=Dictionary(uniqueKeysWithValues:workspace.buffers.values.filter {!$0.readOnly}.map {($0.file.path,$0.text)})
        return TestSourceSnapshot(workspace:engine.origin.absoluteString+"|"+identity+"|"+workspace.sourceNavigationEpoch.uuidString+"|"+buffer.id.uuidString+"|"+String(describing:ObjectIdentifier(engine.session)),request:TestSourceRequest(path:buffer.file.path,source:buffer.text,projectEntry:entry.isEmpty ? nil:entry,sources:sources))
    }
    func current(_ workspace:Workspace)->Bool {guard let (before,facts)=observation,let now=snapshot(workspace) else {return false};return testSourceCurrent(before,facts,now)}
    func refresh(_ workspace:Workspace) async {
        guard let before=snapshot(workspace),let engine=workspace.engine else {notice="Open a source file first.";return}
        closeDebugPreparation(workspace);let id=UUID();ticket=id;reading=true;observation=nil;notice="";defer {if ticket==id {reading=false}}
        do {let facts:SourceTestScan=try await engine.request("POST","/api/tests/source-candidates",body:before.request.body)
            guard ticket==id,workspace.testSources === self else {return}
            guard let now=snapshot(workspace),testSourceCurrent(before,facts,now) else {notice="Source changed during inspection. Refresh candidates.";return}
            observation=(before,facts);page=0
        }catch {if ticket==id,workspace.testSources === self {notice=error.localizedDescription}}
    }
</ui:copy>

Execution requires the model to construct an explicit saved-source request. Prevent overlapping run clicks, retain the returned terminal identity, and refresh only a user-selected test run. Exit state and terminal output remain distinct from structured per-case results.

Debug first reads a saved-test plan, then sends that same immutable request through the distinct `start_test` operation. An ordinary file launch cannot substitute for an unsupported test provider. Latest-choice, editor identity, saved contributor and namespace checks apply both after the HTTP read and before session adoption. Closing the source tab or floating choice retires pending admission; it does not stop an admitted runtime. Retained links name the exact session and original editor identity. Finished or disconnected process readings never manufacture per-case verdicts.

<ui:copy id="source-test-view-apple-1">
    func run(_ candidate:SourceTestCandidate,_ selection:TestSourceSelection,workspace:Workspace) async {
        guard !running,!preparingDebug,let (before,facts)=observation,let now=snapshot(workspace),let engine=workspace.engine,
              let buffer=workspace.currentBuffer else {return}
        let intent=debugTicket
        let observationTicket=ticket
        let owners=workspace.buffers
        func currentChoice()->Bool {
            guard debugTicket==intent,ticket==observationTicket,workspace.showTests,workspace.testSources===self,
                  workspace.engine?.session===engine.session,workspace.currentBuffer===buffer,
                  let latest=snapshot(workspace),testSourceCurrent(before,facts,latest) else{return false}
            return facts.source_hashes.keys.allSatisfy {path in
                let owner=workspace.buffers[path]
                return owners[path]===owner && (owner == nil || (owner?.dirty==false && owner?.saving==false && owner?.resourceDeleted==false))
            }
        }
        running=true;notice="";defer {running=false}
        struct Response:Decodable {
            var kind:String?;var plan:SourceTestDebugPlan?;var id:String?;var state:String?;var exit_code:Int?
            var source_hash:String?;var analysis_fingerprint:String?;var checked_sources:[String:String]?;var target_framework:String?
        }
        do {
            var body=try sourceTestRun(before,facts,now,id:candidate.id,selection:selection)
            var reply:Response=try await engine.request("POST","/api/tests/run-source",body:body)
            var target:String?
            if reply.kind=="framework_choice" {
                guard currentChoice(),let plan=reply.plan,plan.matches(before,facts,candidate,selection),
                      !plan.available,plan.target_framework==nil,let choices=plan.framework_choices,choices.valid else {
                    throw EngineError(message:"Test run framework choice retired or malformed. Refresh candidates.")
                }
                let selected=await withCheckedContinuation { continuation in
                    frameworkSelection=continuation;frameworkChoices=choices.values;frameworkAction="Run"
                }
                guard currentChoice(),let selected else{return}
                target=selected;body["input"]=try choices.input(selected)
                reply=try await engine.request("POST","/api/tests/run-source",body:body)
            }
            guard let id=reply.id,let state=reply.state,let hash=reply.source_hash,
                  let fingerprint=reply.analysis_fingerprint,let contributors=reply.checked_sources,
                  exactUTF8(reply.target_framework,target) else {
                throw EngineError(message:"The test run receipt does not identify the selected target framework.")
            }
            runs.insert(Run(id:id,name:candidate.name,scope:selection == .nameFilter ? "name filter":candidate.containingScopeName,state:state,exit:reply.exit_code,sourceHash:hash,fingerprint:fingerprint,contributors:contributors,targetFramework:target),at:0);selected=id
            notice="Run admitted against saved bytes. Files remain mutable while it executes."
        }catch {notice=error.localizedDescription}
    }
    func sourceClosed(_ buffer:DocumentBuffer,workspace:Workspace) {if preparingDebug,debugSource==buffer.id{closeDebugPreparation(workspace)}}
    func closeDebugPreparation(_ workspace:Workspace) {
        chooseFramework(nil);debugSource=nil;debugTicket=UUID();preparingDebug=false;workspace.debugger?.retireSourceTestPreparation()
    }
    func debug(_ candidate:SourceTestCandidate,_ selection:TestSourceSelection,workspace:Workspace) async {
        guard !running,!preparingDebug,let (before,facts)=observation,let now=snapshot(workspace),let engine=workspace.engine,let buffer=workspace.currentBuffer,let debugger=workspace.debugger,!debugger.active else{notice="Stop the current debugger before choosing test Debug.";return}
        guard let preparation=debugger.claimTestPreparation() else{notice="Stop the current debugger before choosing test Debug.";return}
        func paths(_ nodes:[FileNode])->[String]{nodes.flatMap{[$0.path]+paths($0.children ?? [])}}
        guard unambiguousTestSourcePaths(paths(workspace.rootFiles)+workspace.buffers.values.map{$0.file.path}+Array(facts.source_hashes.keys)) else{notice="Canonically equivalent source-path aliases are unsupported by this native host. Test Debug refused without merging identities.";return}
        let id=UUID(),namespace=workspace.sourceNavigationEpoch,observationTicket=ticket;debugTicket=id;debugSource=buffer.id;preparingDebug=true;notice="Preparing saved test Debug…"
        let contributors=workspace.buffers.values.filter{item in facts.source_hashes.keys.contains(where:{exactUTF8($0,item.file.path)})}.map{($0,$0.id,$0.file.path)}
        let current={ [weak self,weak workspace,weak buffer,weak debugger] ()->Bool in
            guard let self,let workspace,let buffer,let debugger,self.debugTicket==id,self.ticket==observationTicket,workspace.testSources === self,workspace.engine?.origin==engine.origin,workspace.engine?.session === engine.session,workspace.debugger === debugger,workspace.sourceNavigationEpoch==namespace,workspace.currentBuffer === buffer,!buffer.resourceDeleted,!buffer.dirty,!buffer.saving,let latest=self.snapshot(workspace),testSourceCurrent(before,facts,latest),let observation=self.observation,observation.0==before,exactUTF8(observation.1.fingerprint,facts.fingerprint) else{return false}
            return contributors.allSatisfy{item,identity,path in item.id==identity && !item.resourceDeleted && !item.dirty && !item.saving && exactUTF8(item.file.path,path) && workspace.buffers.values.contains(where:{$0 === item}) && exactUTF8(facts.source_hashes.first(where:{exactUTF8($0.key,path)})?.value,nativeSourceHash(item.text))}
        }
        do {
            var body=try sourceTestRun(before,facts,now,id:candidate.id,selection:selection)
            guard current() else{throw EngineError(message:"Save all contributing sources and refresh before test Debug.")}
            var plan:SourceTestDebugPlan=try await engine.request("POST","/api/tests/debug-plan",body:body)
            guard current(),debugger.testPreparationCurrent(preparation) else{if debugTicket==id{preparingDebug=false;notice="Test Debug choice changed during preparation. Refresh saved candidates."};return}
            guard plan.matches(before,facts,candidate,selection) else{throw EngineError(message:"Test Debug plan identity or protocol did not match this saved choice. No Start was sent.")}
            var target:String?
            if let choices=plan.framework_choices {
                guard !plan.available,plan.target_framework==nil,choices.valid else{throw EngineError(message:"Invalid Test Debug framework choices.")}
                let selected=await withCheckedContinuation { continuation in
                    frameworkSelection=continuation;frameworkChoices=choices.values;frameworkAction="Debug"
                }
                guard current(),debugger.testPreparationCurrent(preparation),let selected else {
                    if debugTicket==id {preparingDebug=false;notice="Test Debug framework choice retired."}
                    return
                }
                target=selected;body["input"]=try choices.input(selected)
                plan=try await engine.request("POST","/api/tests/debug-plan",body:body)
                guard current(),debugger.testPreparationCurrent(preparation),plan.matches(before,facts,candidate,selection) else{throw EngineError(message:"Test Debug framework plan retired.")}
            }
            guard exactUTF8(plan.target_framework,target),plan.framework_choices==nil else{throw EngineError(message:"The Test Debug target does not match the selection.")}
            guard plan.available else{throw EngineError(message:([plan.reason ?? "This provider cannot debug the selected test."]+plan.notices).joined(separator:"\n"))}
            debugger.launchSourceTest(buffer,body:body,plan:plan,facts:facts,current:current,admitted:{[weak self] session in
                guard let self else{return};self.preparingDebug=false;self.debugRuns.insert(DebugRun(id:session,name:candidate.name,selection:selection.rawValue,sourceHash:plan.source_hash,fingerprint:plan.analysis_fingerprint,contributors:facts.source_hashes,targetFramework:plan.target_framework),at:0);self.notice="Test debugger admitted. User breakpoints control pausing. Process state is not a per-case verdict."
            },rejected:{[weak self] message in guard let self,self.debugTicket==id else{return};self.preparingDebug=false;self.notice=message},outcome:{[weak self] session,state,exit in
                guard let self,let run=self.debugRuns.firstIndex(where:{$0.id==session}) else{return};self.debugRuns[run].state=state;self.debugRuns[run].exit=exit
            })
        }catch {if debugTicket==id {preparingDebug=false;notice=error.localizedDescription}}
    }
    func inspectDebug(_ run:DebugRun,workspace:Workspace) async {
        guard let debugger=workspace.debugger,debugger.retainedSessionID==run.id else{notice="This debugger reading was replaced. The retained link is historical.";return}
        if let original=debugger.sourceInspectionBuffer(),workspace.buffers.values.contains(where:{$0 === original}) {workspace.showSource(original.file.path)}
        else if let original=debugger.sourceInspectionBuffer(),workspace.retainedResourceEditors.values.contains(where:{$0 === original}) {workspace.show(workspace.retainedResourceTab(original))}
        guard workspace.debugger === debugger,debugger.retainedSessionID==run.id,let buffer=workspace.currentBuffer else{notice="Open a source editor to inspect this retained runtime. Stop remains available from debugger actions.";return}
        workspace.showTests=false;buffer.debugInspection=UUID()
    }
    func refreshRun(_ id:String,workspace:Workspace) async {
        let read=UUID();outputTickets[id]=read
        guard let engine=workspace.engine else {return}
        struct Summary:Decodable {var id:String;var state:String;var exit_code:Int?}
        struct Sessions:Decodable {var sessions:[Summary]}
        do {async let sessions:Sessions=engine.request("GET","/api/terminals")
            async let screen:TerminalPage=engine.request("GET","/api/terminals/"+id+"/output",query:[URLQueryItem(name:"view",value:"screen"),URLQueryItem(name:"offset",value:"0"),URLQueryItem(name:"limit",value:"16384")])
            let (list,output)=try await (sessions,screen)
            guard outputTickets[id]==read,workspace.testSources === self,let index=runs.firstIndex(where:{$0.id==id}) else {return}
            let summary=list.sessions.first(where:{$0.id==id});runs[index].state=summary?.state ?? "session unavailable";runs[index].exit=summary?.exit_code
            runs[index].output=String(decoding:output.bytes,as:UTF8.self)+(output.next == nil ? "":"\n[Screen page truncated. Open terminal for retained output.]")
        }catch {if outputTickets[id]==read,workspace.testSources === self {notice=error.localizedDescription}}
    }
}
</ui:copy>

A compiler-reported source point is precise only while its SHA-256 matches the current loaded buffer. Recheck after asynchronous loading and pass the exact source through existing guarded navigation. Reading an unopened destination does not activate or replace the current editor.

<ui:copy id="source-test-view-apple-2">
extension Workspace {
    func navigateTestPoint(_ point:TestSourcePoint) async {
        guard showTests else { return }
        let model = testSources, presentation = testSourcesPresentation
        let alive = { self.showTests && self.testSources === model && self.testSourcesPresentation == presentation }
        let prepared = beginSourceNavigationPreparation()
        func find(_ files:[FileNode])->FileNode? {for file in files {if file.path==point.path {return file};if let child=find(file.children ?? []) {return child}};return nil}
        guard let file=buffers[point.path]?.file ?? find(rootFiles),!file.dir else {testSources.notice="Source no longer listed. Refresh files and candidates.";return}
        do {
            let buffer = try await loadBuffer(file), source = buffer.text, revision = buffer.sourceEditIdentity
            let hash = await Task.detached { nativeSourceHash(source) }.value
            guard alive(), prepared() else { return }
            let sourceCurrent = { alive() && self.buffers[point.path] === buffer && buffer.sourceEditIdentity == revision }
            guard sourceCurrent(), hash == point.hash.lowercased() else { model.notice = "Source changed. Refresh candidates before navigating."; return }
            await openSemanticLocation(SemanticLocation(uri:languageURI(point.path),line:point.line-1,character:point.character),
                allowDirty:true,expectedSource:source,isCurrent:sourceCurrent,onRevealed:{showTests=false})
        }catch {if alive(), prepared(){model.notice=error.localizedDescription}}
    }
}
</ui:copy>

Render paged candidates, explicit name-filter/containing-scope choices, partial/unsupported notices and retained output. The floating surface leaves editor geometry unchanged. Closing it does not stop a runner or discard the observed terminal identity. No automatic runner discovery or result-status inference is hidden in rendering.

<ui:copy id="source-test-view-apple-3">
struct TestSourcesView:View {
    var workspace:Workspace
    private var model:TestSourcesModel {workspace.testSources}
    var body:some View {
        @Bindable var model=model
        let valid=model.current(workspace)
        let candidates=(model.observation?.1.candidates ?? []).filter {model.query.isEmpty || ($0.name+" "+$0.target.path).localizedCaseInsensitiveContains(model.query)}
        let last=max(0,(candidates.count-1)/100),page=min(model.page,last)
        ScrollView {VStack(alignment:.leading,spacing:8) {
            HStack {Text("Source tests").font(.headline);Spacer();Button("Close"){model.closeDebugPreparation(workspace);workspace.showTests=false;workspace.currentBuffer?.focusSource?()}}
            Text("Source declarations are candidates. Name filters may match several cases; parameterized cases need runner discovery. Terminal runs are separate from per-case verification.").font(.caption)
            Text(workspace.currentBuffer?.file.path ?? "No source selected").font(.caption)
            TextField("Construction entry (optional)",text:$model.entry).textFieldStyle(.roundedBorder)
            Button(model.reading ? "Reading source…":"Refresh candidates"){Task {await model.refresh(workspace)}}.disabled(reason: model.reading ? "Wait for the current reading to load." : workspace.currentBuffer==nil ? "Open a source file to discover test candidates." : nil)
            if let (_,facts)=model.observation {Text("\(valid ? "Source observation":"Stale observation — refresh before running") · \(facts.scope) · \(facts.syntax_complete ? "parsed":"partial syntax")").font(.caption)
                ForEach(facts.notices+facts.unsupported_languages.map {"No source detector: "+$0}+facts.unclassified_outputs.map {"Unclassified output: "+$0},id:\.self){Text($0).font(.caption)}
            }
            if !model.frameworkChoices.isEmpty {
                Text("Choose a Test "+model.frameworkAction+" target framework").font(.caption)
                ForEach(model.frameworkChoices,id:\.self){value in
                    Button(value){model.chooseFramework(value)}.disabled(reason: !valid ? "Refresh the candidate against the current source." : nil)
                }
                Button("Cancel framework selection"){model.closeDebugPreparation(workspace)}
            }
            if !model.notice.isEmpty {Text(model.notice).font(.caption).textSelection(.enabled).accessibilityLabel("Test notice")}
            TextField("Filter source tests",text:$model.query).textFieldStyle(.roundedBorder).onChange(of:model.query){_,_ in model.page=0}
            ForEach(Array(candidates.dropFirst(page*100).prefix(100))) {item in VStack(alignment:.leading) {
                Text(item.name).fontWeight(.semibold);Text("\(item.confidence) · \(item.target.path):\(item.target.line)").font(.caption)
                Button("\(item.source == nil ? "Open runtime source":"Open authored source") \(item.point.line)"){Task {await workspace.navigateTestPoint(item.point)}}.disabled(reason: !valid ? "Refresh the candidate against the current source." : nil)
                HStack {Button("Run name filter"){Task {await model.run(item,.nameFilter,workspace:workspace)}}.disabled(reason: !valid ? "Refresh the candidate against the current source." : model.running ? "A test run is in progress." : item.name_filter==nil ? "This candidate has no exact name filter. Use its containing scope." : nil)
                    Button("Run containing \(item.containingScopeName) scope"){Task {await model.run(item,.containingScope,workspace:workspace)}}.disabled(reason: !valid ? "Refresh the candidate against the current source." : model.running ? "A test run is in progress." : nil)}
                HStack {Button("Debug filter"){Task {await model.debug(item,.nameFilter,workspace:workspace)}}.disabled(reason: !valid ? "Refresh the candidate against the current source." : item.name_filter?.isEmpty != false ? "This candidate has no exact name filter. Use its containing scope." : exactUTF8(item.confidence,"dynamic") ? "This candidate has a dynamic test name. Use its containing scope." : workspace.debugger?.active==true ? "Stop the current debugger session first." : nil).accessibilityLabel("Debug filter \(item.name_filter ?? item.name)")
                    Button("Debug containing \(item.containingScopeName) scope"){Task {await model.debug(item,.containingScope,workspace:workspace)}}.disabled(reason: !valid ? "Refresh the candidate against the current source." : workspace.debugger?.active==true ? "Stop the current debugger session first." : nil).accessibilityLabel("Debug containing \(item.containingScopeName) scope for \(item.name)").accessibilityHint("Includes other tests in the selected runner scope.")}
            }}
            if model.observation != nil,candidates.isEmpty {Text("No source candidates returned. This does not prove the project has no tests.").font(.caption)}
            if last>0 {HStack {Button("Previous"){model.page=page-1}.disabled(reason: page==0 ? "You’re on the first page." : nil);Text("\(page+1)/\(last+1)");Button("Next"){model.page=page+1}.disabled(reason: page==last ? "You’re on the last page." : nil)}}
            Divider();Text("Retained test debugger sessions (\(model.debugRuns.count))").font(.headline)
            Text("Debugger/process outcomes are not structured per-case results. Checked sources identify saved admission; files remain mutable during execution.").font(.caption)
            ForEach(model.debugRuns){run in VStack(alignment:.leading){Button("Inspect debugger · \(run.name) · \(run.selection.replacingOccurrences(of:"_",with:" "))"){Task {await model.inspectDebug(run,workspace:workspace)}};Text("Session "+run.id+" · "+(workspace.debugger?.retainedSessionID==run.id ? workspace.debugger?.status ?? run.state:run.state )+(run.exit.map{" · process exit \($0)"} ?? "")).font(.caption);DisclosureGroup("Saved admission revisions"){if let target=run.targetFramework{Text("Target framework: "+target)};Text(run.fingerprint+"\n"+run.contributors.keys.sorted().map{"\($0): \(run.contributors[$0]!)"}.joined(separator:"\n")).font(.system(.caption,design:.monospaced)).textSelection(.enabled)}}}
            Divider();Text("Retained test runs (\(model.runs.count))").font(.headline)
            ForEach(model.runs) {run in Button("\(run.name) · \(run.scope)\(run.targetFramework.map{" · "+$0} ?? "") · \(run.state)\(run.exit.map {" · exit \($0)"} ?? "")"){model.selected=run.id;Task {await model.refreshRun(run.id,workspace:workspace)}}}
            if let run=model.runs.first(where:{$0.id==model.selected}) {
                HStack {Button("Refresh this run"){Task {await model.refreshRun(run.id,workspace:workspace)}};Button("Open terminal output"){workspace.terminal.id=run.id;workspace.terminal.error="";workspace.showUtility(.terminal);workspace.showTests=false}}
                DisclosureGroup("Saved revisions checked at admission") {Text("Files were not frozen during execution. These revisions identify this run, not current verification.").font(.caption);Text(run.fingerprint+"\nTarget: "+run.sourceHash+"\n"+run.contributors.keys.sorted().map {"\($0): \(run.contributors[$0]!)"}.joined(separator:"\n")).font(.system(.caption,design:.monospaced)).textSelection(.enabled)}
                Text(run.output.isEmpty ? "Select or refresh this run to read its output.":run.output).font(.system(.caption,design:.monospaced)).textSelection(.enabled)
            }
        }.padding()}.frame(minWidth:320,idealWidth:600,maxWidth:760,minHeight:240,idealHeight:600,maxHeight:760)
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/TestSourcesView.swift"><ui:paste select="#source-test-view-apple-0"/><ui:paste select="#source-test-view-apple-1"/><ui:paste select="#source-test-view-apple-2"/><ui:paste select="#source-test-view-apple-3"/></ui:file>
</ui:doc>
