<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep an Android source-test debug choice tied to its observation

For maintainers connecting source-adjacent test debugging to the existing native
debugger. This mechanism prepares a guarded choice; it does not launch a runner,
advertise a supported test framework, or turn a debug process exit into a test
verdict. The engine still owns saved-source admission and runner planning.

Reuse the existing source-test request. Its opaque candidate identity and
analysis fingerprint describe a declaration or family, rather than a discovered
runner case. A containing-scope choice remains explicit. A missing name filter
cannot silently become a file run.

## Capture values and editor lifetimes independently

Defensive copies prevent a caller's mutable source map or candidate list from
changing a held choice. Object identities distinguish a retained editor and its
workspace services from a same-spelling replacement with identical bytes. The
observation identity retires a choice when its source-test reading is refreshed;
the namespace epoch retires it across an authoritative resource transition.

<ui:copy id="test-debug-android-policy">
package com.hickorydocs.simple

import java.util.Collections
import java.util.UUID
import org.json.JSONObject

data class TestDebugContext(
    val workspace:Any,
    val engine:Any,
    val debugger:Any,
    val editor:Any,
    val observation:Any,
    val namespace:Long,
) {
    fun same(other:TestDebugContext)=workspace===other.workspace&&engine===other.engine&&debugger===other.debugger&&editor===other.editor&&observation===other.observation&&namespace==other.namespace
}

data class TestDebugHostState(val saved:Boolean,val saving:Boolean,val deleted:Boolean,val activeSession:Boolean)

class TestDebugChoice internal constructor(
    val identity:String,
    val context:TestDebugContext,
    internal val snapshot:TestSourceSnapshot,
    internal val facts:SourceTestScan,
    val candidate:SourceTestCandidate,
    val selection:TestSourceSelection,
)

private fun <K,V> testDebugMap(values:Map<K,V>):Map<K,V> = Collections.unmodifiableMap(LinkedHashMap(values))
private fun <T> testDebugList(values:List<T>):List<T> = Collections.unmodifiableList(ArrayList(values))
private fun testDebugSnapshot(value:TestSourceSnapshot)=value.copy(request=value.request.copy(sources=testDebugMap(value.request.sources)))
private fun testDebugFacts(value:SourceTestScan)=value.copy(
    sourceHashes=testDebugMap(value.sourceHashes),
    candidates=testDebugList(value.candidates.map{it.copy(source=it.source?.copy(),target=it.target.copy())}),
    notices=testDebugList(value.notices),
    unsupportedLanguages=testDebugList(value.unsupportedLanguages),
    unclassifiedOutputs=testDebugList(value.unclassifiedOutputs),
    unusedSources=testDebugList(value.unusedSources),
)

fun testDebugProtocolSupported(catalog:JSONObject)=
    (catalog.opt("test_debug_protocol") as? Number)?.toString()?.toIntOrNull()==1

class TestDebugChoices {
    var current:TestDebugChoice?=null
        private set

    fun cancel(){current=null}
    fun isCurrent(choice:TestDebugChoice)=current===choice

    fun offer(context:TestDebugContext,snapshot:TestSourceSnapshot,facts:SourceTestScan,candidate:String,selection:TestSourceSelection):TestDebugChoice {
        cancel()
        val before=testDebugSnapshot(snapshot)
        val observation=testDebugFacts(facts)
        // Validate the existing saved-run selection semantics before retaining it.
        sourceTestRun(before,observation,before,candidate,selection)
        val selected=observation.candidates.first{it.id==candidate}
        return TestDebugChoice(UUID.randomUUID().toString(),context,before,observation,selected,selection).also{current=it}
    }

    fun take(choice:TestDebugChoice,context:TestDebugContext,now:TestSourceSnapshot,state:TestDebugHostState,catalog:JSONObject):JSONObject {
        require(isCurrent(choice)){"The test debug choice was replaced or closed. Choose the current source test again."}
        require(choice.context.same(context)){"The source editor, observation or workspace namespace changed. Refresh source tests before debugging."}
        require(state.saved&&!state.saving&&!state.deleted){"Save or restore the displayed source before debugging its tests."}
        require(!state.activeSession){"A debugger session is already active. Inspect or stop it before debugging another test."}
        require(testDebugProtocolSupported(catalog)){"Test debugging is unavailable from this engine. Reconnect with test-debug protocol 1 support before launching."}
        val request=sourceTestRun(choice.snapshot,choice.facts,now,choice.candidate.id,choice.selection)
        // The caller invokes take immediately before its wire send. A lost send
        // or response cannot reuse this choice; another explicit choice is needed.
        current=null
        return request
    }
}

// A plan describes an available provider, but grants no execution. Start rechecks
// saved contributors; its receipt must match every retained descriptor field.
data class TestDebugFrameworkChoices(val values:List<String>,val manifestHash:String) {
    fun input(framework:String):JSONObject {
        require(framework in values){"Choose a declared target framework."}
        return JSONObject().put("kind","saved_framework").put("framework",framework).put("manifest_hash",manifestHash)
    }
}
class TestDebugPlan private constructor(private val value:JSONObject) {
    val available get()=value.getBoolean("available")
    val reason get()=value.optString("reason","This test provider cannot debug the selected scope.")
    val sourceURI get()=value.getString("source_uri")
    val sourceHash get()=value.getString("source_hash")
    val framework get()=value.getString("framework")
    val targetFramework get()=value.opt("target_framework") as? String
    fun frameworkChoices():TestDebugFrameworkChoices? {
        if(!value.has("framework_choices"))return null
        val choices=value.getJSONObject("framework_choices")
        val values=choices.getJSONArray("values").let {array->(0 until array.length()).map{array.get(it) as String}}
        val hash=choices.getString("manifest_hash")
        require(!available&&targetFramework==null&&values.size>1&&values.distinct().size==values.size&&values.all{it.isNotEmpty()}&&hash.matches(Regex("[0-9a-f]{64}"))){"Invalid Test Debug framework choices."}
        return TestDebugFrameworkChoices(values,hash)
    }
    val notices get()=value.getJSONArray("notices").let {a->(0 until a.length()).map{a.getString(it)}}
    fun admits(binding:JSONObject?,facts:SourceTestScan):Boolean {
        if(binding==null||(binding.opt("version") as? Number)?.toString()?.toIntOrNull()!=1)return false
        val fields=listOf("workspace_id","input_path","input_hash","analysis_fingerprint","candidate_id","candidate_name","language","framework","target_framework")
        if(fields.any{binding.opt(it)!=value.opt(it)}||binding.optJSONObject("selection")?.optString("kind")!=value.getJSONObject("selection").getString("kind"))return false
        val hashes=binding.optJSONObject("checked_sources") ?: return false
        return hashes.keys().asSequence().associateWith{hashes.opt(it)}==facts.sourceHashes
    }
    companion object {
        fun decode(reply:JSONObject,choice:TestDebugChoice):TestDebugPlan {
            val value=JSONObject(reply.toString());val facts=choice.facts;val before=choice.snapshot
            require(!value.has("target_framework")||value.opt("target_framework") is String){"Invalid Test Debug target framework."}
            require(facts.workspaceID.isNotEmpty()&&facts.inputHash.matches(Regex("[0-9a-f]{64}"))&&(value.opt("version") as? Number)?.toString()?.toIntOrNull()==1&&testDebugProtocolSupported(value)){"Unsupported test debug plan."}
            val expected=mapOf("workspace_id" to facts.workspaceID,"input_path" to facts.inputPath,"input_hash" to facts.inputHash,"source_hash" to facts.inputHash,"analysis_fingerprint" to facts.fingerprint,"candidate_id" to choice.candidate.id,"candidate_name" to choice.candidate.name,"language" to choice.candidate.language,"source_uri" to languageURI(facts.inputPath))
            require(expected.all{(key,text)->value.optString(key)==text}&&value.getJSONObject("selection").getString("kind")==choice.selection.wire&&facts.sourceHashes[facts.inputPath]==facts.inputHash&&debugHash(before.request.source)==facts.inputHash){"The test debug plan does not match the captured saved source and selection. Refresh candidates."}
            return TestDebugPlan(value)
        }
    }
}
</ui:copy>

## Check the admission boundary without inventing a launch protocol

These focused tests exercise immutable choice, exact plan and receipt binding, and the dedicated debugger transport admission boundary. The floating source-test adapter calls the final one-shot check after provider planning. The shared engine independently recomputes the scan, candidate, target bytes and saved contributors before any runner effect. Model checks alone do not prove real provider execution.

<ui:copy id="test-debug-android-witness">
package com.hickorydocs.simple

import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Test
import kotlinx.coroutines.async

class TestDebugTest {
    private val supported=JSONObject().put("test_debug_protocol",1)
    private val ready=TestDebugHostState(true,false,false,false)
    private fun context()=TestDebugContext(Any(),Any(),Any(),Any(),Any(),0)
    private fun fixture(sources:Map<String,String> = mapOf("helper.md" to "helper","unused.md" to "other")):Pair<TestSourceSnapshot,SourceTestScan> {
        val before=TestSourceSnapshot("workspace",TestSourceRequest("cases.md","source","project.md",sources))
        val point=TestSourcePoint("tests/test_case.py",4,0,"target-hash")
        val candidate=SourceTestCandidate("opaque-candidate","python","file","test_case","test_case","syntax",null,point)
        return before to SourceTestScan(1,"cases.md","analysis-fingerprint",mapOf("cases.md" to "source-hash","helper.md" to "helper-hash"),listOf(candidate),"project",true,emptyList(),emptyList(),emptyList(),listOf("unused.md"))
    }
    private fun refuses(body:()->Unit){assertTrue(runCatching(body).isFailure)}

    @Test fun planAndReceiptBindEverySavedDescriptorAndContributor(){
        val (before,old)=fixture();val hash=debugHash(before.request.source)
        val facts=old.copy(workspaceID="server-workspace",inputHash=hash,sourceHashes=mapOf("cases.md" to hash,"helper.md" to "helper-hash"))
        val model=TestDebugChoices();val choice=model.offer(context(),before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        val value=JSONObject().put("version",1).put("test_debug_protocol",1).put("available",true).put("workspace_id",facts.workspaceID).put("input_path",facts.inputPath).put("input_hash",hash).put("source_hash",hash).put("analysis_fingerprint",facts.fingerprint).put("candidate_id",choice.candidate.id).put("candidate_name",choice.candidate.name).put("selection",JSONObject().put("kind","name_filter")).put("language","python").put("framework","pytest").put("source_uri",languageURI(facts.inputPath)).put("notices",org.json.JSONArray())
        val plan=TestDebugPlan.decode(value,choice)
        val offered=JSONObject(value.toString()).put("available",false).put("framework_choices",
            JSONObject().put("values",org.json.JSONArray(listOf("net8.0","net10.0"))).put("manifest_hash",hash))
        val options=TestDebugPlan.decode(offered,choice).frameworkChoices()!!
        assertEquals("net10.0",options.input("net10.0").getString("framework"))
        assertEquals(hash,options.input("net10.0").getString("manifest_hash"))
        refuses{options.input("net9.0")}
        val chosen=TestDebugPlan.decode(JSONObject(value.toString()).put("target_framework","net10.0"),choice)
        val binding=JSONObject(value.toString()).put("checked_sources",JSONObject(facts.sourceHashes))
        assertTrue(plan.admits(binding,facts));assertFalse(plan.admits(null,facts))
        assertFalse(chosen.admits(binding,facts))
        assertTrue(chosen.admits(JSONObject(binding.toString()).put("target_framework","net10.0"),facts))
        assertFalse(chosen.admits(JSONObject(binding.toString()).put("target_framework","net8.0"),facts))
        for(key in listOf("workspace_id","input_path","input_hash","analysis_fingerprint","candidate_id","candidate_name","language","framework"))assertFalse(plan.admits(JSONObject(binding.toString()).put(key,"changed"),facts))
        assertFalse(plan.admits(JSONObject(binding.toString()).put("checked_sources",JSONObject(mapOf("cases.md" to hash))),facts))
        assertFalse(plan.admits(JSONObject(binding.toString()).put("checked_sources",JSONObject(facts.sourceHashes+mapOf("extra" to "hash"))),facts))
        for(key in listOf("workspace_id","input_path","input_hash","source_hash","analysis_fingerprint","candidate_id","candidate_name","language","source_uri"))refuses{TestDebugPlan.decode(JSONObject(value.toString()).put(key,"changed"),choice)}
        value.put("candidate_name","mutated after decode");assertTrue(plan.admits(binding,facts))
    }

    @Test fun dedicatedTransportRejectsStaleOwnedReceiptAndRetainsProcessOutcome()=kotlinx.coroutines.runBlocking {
        val (before,old)=fixture();val hash=debugHash(before.request.source)
        val facts=old.copy(workspaceID="server-workspace",inputHash=hash,sourceHashes=mapOf("cases.md" to hash))
        val choices=TestDebugChoices();val choice=choices.offer(context(),before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        val descriptor=JSONObject().put("version",1).put("test_debug_protocol",1).put("available",true).put("workspace_id",facts.workspaceID).put("input_path",facts.inputPath).put("input_hash",hash).put("source_hash",hash).put("analysis_fingerprint",facts.fingerprint).put("candidate_id",choice.candidate.id).put("candidate_name",choice.candidate.name).put("selection",JSONObject().put("kind","name_filter")).put("language","python").put("framework","pytest").put("source_uri",languageURI(facts.inputPath)).put("notices",org.json.JSONArray())
        val plan=TestDebugPlan.decode(descriptor,choice);val binding=JSONObject(descriptor.toString()).put("checked_sources",JSONObject(facts.sourceHashes))
        val file=FileNode("cases.md","cases.md",false,emptyList(),null,null);val buffer=DocumentBuffer(file,FileText(before.request.source,"saved"))
        val debug=NativeDebugger(Engine("http://127.0.0.1:1"),this);val sent=mutableListOf<JSONObject>();debug.emitForTest={sent+=it};var current=true;var admitted:String?=null;var rejected="";var outcome=""
        fun started(request:JSONObject,session:String)=JSONObject().put("event","started").put("request_id",request.getString("request_id")).put("doc",request.getString("doc")).put("session",session).put("source_hash",hash).put("source_test",binding)
        suspend fun launch(){debug.launchSourceTest(buffer,JSONObject().put("candidate_id",choice.candidate.id),plan,facts,{current},{admitted=it},{rejected=it},{id,state,exit->outcome="$id:$state:$exit"})}
        try {
            val unsupported=TestDebugPlan.decode(JSONObject(descriptor.toString()).put("available",false).put("reason","Runner does not provide test debugging"),choice)
            debug.launchSourceTest(buffer,JSONObject(),unsupported,facts,{true},{error("unexpected admission")},{rejected=it},{_,_,_->})
            assertTrue(sent.isEmpty());assertTrue(rejected.contains("No Start"))
            launch();val first=sent.last();assertEquals("start_test",first.getString("op"));assertFalse(first.has("profile"));assertFalse(first.has("program"));assertEquals(0,first.getJSONArray("breakpoints").length())
            current=false;debug.receive(started(first,"retired"));assertNull(admitted);assertTrue(rejected.isNotBlank());assertEquals("stop",sent.last().getString("op"));assertEquals("retired",sent.last().getString("session"))
            current=true;launch();val held=sent.last();val heldID=held.getString("request_id")
            val ready=JSONObject().put("event","test_preparing").put("request_id",heldID)
                .put("doc",held.getString("doc")).put("wait_ms",180_000).put("source_test",binding)
            debug.receive(JSONObject(ready.toString()).put("wait_ms",180_001))
            debug.receive(JSONObject(ready.toString()).put("request_id","foreign"))
            debug.receive(JSONObject(ready.toString()).put("session","fake"))
            assertEquals("",debug.message)
            debug.receive(ready);debug.receive(ready)
            assertTrue(debug.message.contains("Preparing the saved test"));assertNull(admitted)
            // The callback armed for 30 seconds must retire without expiring this request.
            debug.expireSourceTestPreparation(heldID)
            assertEquals("starting",debug.status)
            debug.expireSourceTestPreparation(heldID,preparing=true)
            assertTrue(rejected.contains("preparation wait"))
            val late=started(held,"late-owned");debug.receive(late);debug.receive(late)
            assertNull(admitted);assertEquals("stop",sent.last().getString("op"))
            assertEquals("late-owned",sent.last().getString("session"))
            current=true;launch();val second=sent.last();val count=sent.size
            debug.receive(started(first,"foreign").put("request_id","unknown"));assertEquals(count,sent.size);assertNull(admitted)
            debug.receive(started(second,"current"));assertEquals("current",admitted)
            val activeCount=sent.size;launch();assertEquals(activeCount,sent.size);assertTrue(rejected.contains("another debugger"))
            current=false;debug.receive(JSONObject().put("event","finished").put("session","current").put("exit_code",0));assertEquals("current:finished:0",outcome)
        }finally{debug.close()}
    }

    @Test(timeout=10000) fun dismissAndReopenCannotReviveDelayedPlan()=kotlinx.coroutines.runBlocking {
        val entered=java.util.concurrent.CountDownLatch(1);val release=java.util.concurrent.CountDownLatch(1);val reply=java.util.concurrent.atomic.AtomicReference("{}")
        val server=com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1",0),0)
        server.createContext("/api/tests/debug-plan"){exchange->entered.countDown();release.await(5,java.util.concurrent.TimeUnit.SECONDS);val bytes=reply.get().toByteArray();exchange.sendResponseHeaders(200,bytes.size.toLong());exchange.responseBody.use{it.write(bytes)}};server.start()
        val engine=Engine("http://127.0.0.1:${server.address.port}");val workspace=Workspace(this);workspace.engine=engine
        val file=FileNode("cases.md","cases.md",false,emptyList(),null,null);val buffer=DocumentBuffer(file,FileText("source","saved"));workspace.buffers[file.path]=buffer;workspace.show(file.path);workspace.showTests=true
        val debug=NativeDebugger(engine,this);workspace.debugger=debug;val sent=mutableListOf<JSONObject>();debug.emitForTest={sent+=it}
        val model=workspace.testSources;val before=model.snapshot(workspace)!!;val (_,old)=fixture();val hash=debugHash(before.request.source);val facts=old.copy(workspaceID="server-workspace",inputHash=hash,sourceHashes=mapOf("cases.md" to hash));model.observation=before to facts
        val candidate=facts.candidates.single()
        val descriptor=JSONObject().put("version",1).put("test_debug_protocol",1).put("available",true).put("workspace_id",facts.workspaceID).put("input_path",facts.inputPath).put("input_hash",hash).put("source_hash",hash).put("analysis_fingerprint",facts.fingerprint).put("candidate_id",candidate.id).put("candidate_name",candidate.name).put("selection",JSONObject().put("kind","name_filter")).put("language","python").put("framework","pytest").put("source_uri",languageURI(facts.inputPath)).put("notices",org.json.JSONArray())
        assertTrue(TestDebugPlan.decode(descriptor,TestDebugChoices().offer(context(),before,facts,candidate.id,TestSourceSelection.NAME_FILTER)).available);reply.set(descriptor.toString())
        try {
            val pending=async{model.debug(facts.candidates.single(),TestSourceSelection.NAME_FILTER,workspace)}
            repeat(100){if(entered.count>0)kotlinx.coroutines.delay(10)};assertEquals(0L,entered.count);assertTrue(model.debugging)
            workspace.showTests=false;assertFalse(model.debugging);workspace.showTests=true;release.countDown();pending.await()
            assertTrue(sent.isEmpty());assertFalse(model.debugging);assertEquals("idle",debug.status)
        }finally{release.countDown();debug.close();server.stop(0)}
    }

    @Test(timeout=10000) fun frameworkPickerWaitsForChoiceAndDismissalRetiresIt()=kotlinx.coroutines.runBlocking {
        val reply=java.util.concurrent.atomic.AtomicReference(JSONObject())
        val requests=java.util.concurrent.CopyOnWriteArrayList<JSONObject>()
        val server=com.sun.net.httpserver.HttpServer.create(java.net.InetSocketAddress("127.0.0.1",0),0)
        server.createContext("/api/tests/debug-plan"){exchange->
            val request=JSONObject(exchange.requestBody.bufferedReader().readText())
            requests.add(request)
            val descriptor=JSONObject(reply.get().toString())
            if(request.getJSONObject("input").getString("kind")=="saved_framework"){
                descriptor.remove("framework_choices")
                descriptor.put("available",true).put("target_framework",request.getJSONObject("input").getString("framework"))
            }
            val bytes=descriptor.toString().toByteArray()
            exchange.sendResponseHeaders(200,bytes.size.toLong());exchange.responseBody.use{it.write(bytes)}
        }
        server.createContext("/api/tests/run-source"){exchange->
            val request=JSONObject(exchange.requestBody.bufferedReader().readText())
            requests.add(request)
            val selected=request.getJSONObject("input")
            val result=if(selected.getString("kind")=="saved_framework"){
                JSONObject().put("id","run-owned").put("state","running").put("source_hash",reply.get().getString("source_hash"))
                    .put("analysis_fingerprint",reply.get().getString("analysis_fingerprint")).put("checked_sources",JSONObject())
                    .put("target_framework",selected.getString("framework"))
            }else JSONObject().put("kind","framework_choice").put("plan",reply.get())
            val bytes=result.toString().toByteArray()
            exchange.sendResponseHeaders(200,bytes.size.toLong());exchange.responseBody.use{it.write(bytes)}
        };server.start()
        val engine=Engine("http://127.0.0.1:${server.address.port}");val workspace=Workspace(this);workspace.engine=engine
        val file=FileNode("cases.md","cases.md",false,emptyList(),null,null);val buffer=DocumentBuffer(file,FileText("source","saved"))
        workspace.buffers[file.path]=buffer;workspace.show(file.path);workspace.showTests=true
        val debug=NativeDebugger(engine,this);workspace.debugger=debug;val sent=mutableListOf<JSONObject>();debug.emitForTest={sent+=it}
        val model=workspace.testSources;val before=model.snapshot(workspace)!!;val (_,old)=fixture();val hash=debugHash(before.request.source)
        val facts=old.copy(workspaceID="server-workspace",inputHash=hash,sourceHashes=mapOf("cases.md" to hash));model.observation=before to facts
        val candidate=facts.candidates.single()
        val descriptor=JSONObject().put("version",1).put("test_debug_protocol",1).put("available",false).put("workspace_id",facts.workspaceID).put("input_path",facts.inputPath).put("input_hash",hash).put("source_hash",hash).put("analysis_fingerprint",facts.fingerprint).put("candidate_id",candidate.id).put("candidate_name",candidate.name).put("selection",JSONObject().put("kind","name_filter")).put("language",candidate.language).put("framework","VSTest").put("source_uri",languageURI(facts.inputPath)).put("notices",org.json.JSONArray())
        descriptor.put("framework_choices",JSONObject().put("values",org.json.JSONArray(listOf("net8.0","net10.0"))).put("manifest_hash",hash));reply.set(descriptor)
        try {
            val run=async{model.run(candidate,TestSourceSelection.NAME_FILTER,workspace)}
            repeat(100){if(model.frameworkChoices.isEmpty())kotlinx.coroutines.delay(10)}
            assertEquals("Run",model.frameworkAction);assertEquals(1,requests.size)
            model.chooseFramework("net8.0");run.await()
            assertEquals("net8.0",model.runs.single().targetFramework)
            assertEquals(2,requests.size);assertTrue(sent.isEmpty())
            val cancelled=async{model.debug(candidate,TestSourceSelection.NAME_FILTER,workspace)}
            repeat(100){if(model.frameworkChoices.isEmpty())kotlinx.coroutines.delay(10)}
            assertEquals(listOf("net8.0","net10.0"),model.frameworkChoices);assertTrue(sent.isEmpty())
            workspace.showTests=false;cancelled.await();assertTrue(model.frameworkChoices.isEmpty());assertTrue(sent.isEmpty())
            workspace.showTests=true
            val selected=async{model.debug(candidate,TestSourceSelection.NAME_FILTER,workspace)}
            repeat(100){if(model.frameworkChoices.isEmpty())kotlinx.coroutines.delay(10)}
            assertTrue(model.frameworkChoices.isNotEmpty())
            model.chooseFramework("net10.0");selected.await()
            val input=sent.single{it.getString("op")=="start_test"}.getJSONObject("source_test").getJSONObject("input")
            assertEquals("net10.0",input.getString("framework"));assertEquals(hash,input.getString("manifest_hash"))
            assertEquals(5,requests.size)
        }finally{model.closeDebugPreparation();debug.close();server.stop(0)}
    }

    @Test fun exactChoiceProducesExistingSavedRequestOnce(){
        val (before,facts)=fixture();val context=context();val model=TestDebugChoices()
        val choice=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        val request=model.take(choice,context,before,ready,supported)
        assertEquals("saved",request.getJSONObject("input").getString("kind"))
        assertEquals("analysis-fingerprint",request.getString("fingerprint"))
        assertEquals("opaque-candidate",request.getString("candidate_id"))
        assertEquals("name_filter",request.getJSONObject("selection").getString("kind"))
        assertFalse(request.has("argv"));assertFalse(request.has("program"));assertFalse(request.has("profile"))
        assertFalse(model.isCurrent(choice));refuses{model.take(choice,context,before,ready,supported)}
    }

    @Test fun heldChoiceCannotBecomeAnotherEditorOrObservation(){
        val (before,facts)=fixture();val context=context();val model=TestDebugChoices()
        val choice=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        for(now in listOf(context.copy(workspace=Any()),context.copy(engine=Any()),context.copy(debugger=Any()),context.copy(editor=Any()),context.copy(observation=Any()),context.copy(namespace=1))){
            refuses{model.take(choice,now,before,ready,supported)};assertTrue(model.isCurrent(choice))
        }
        val replacement=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.CONTAINING_SCOPE)
        assertFalse(model.isCurrent(choice));refuses{model.take(choice,context,before,ready,supported)}
        model.cancel();refuses{model.take(replacement,context,before,ready,supported)}
    }

    @Test fun currentSourceAndSavedHostStateRemainAuthoritative(){
        val (before,facts)=fixture();val context=context();val model=TestDebugChoices()
        val choice=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        for(now in listOf(before.copy(workspace="other"),before.copy(request=before.request.copy(source="edited")),before.copy(request=before.request.copy(sources=mapOf("helper.md" to "changed"))))){
            refuses{model.take(choice,context,now,ready,supported)}
        }
        for(state in listOf(ready.copy(saved=false),ready.copy(saving=true),ready.copy(deleted=true),ready.copy(activeSession=true))){refuses{model.take(choice,context,before,state,supported)}}
        val unrelated=before.copy(request=before.request.copy(sources=mapOf("helper.md" to "helper","unused.md" to "unrelated draft")))
        assertEquals("opaque-candidate",model.take(choice,context,unrelated,ready,supported).getString("candidate_id"))
    }

    @Test fun missingOrForeignProtocolNeverConsumesALaunchChoice(){
        val (before,facts)=fixture();val context=context();val model=TestDebugChoices()
        val choice=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        for(value in listOf<Any?>(null,0,2,true,"1",1.5)){
            val catalog=JSONObject();if(value!=null)catalog.put("test_debug_protocol",value)
            assertFalse(testDebugProtocolSupported(catalog));refuses{model.take(choice,context,before,ready,catalog)};assertTrue(model.isCurrent(choice))
        }
        assertTrue(testDebugProtocolSupported(supported));model.cancel()
    }

    @Test fun mutableCallerMapsCannotRewriteHeldAnalysis(){
        val sources=mutableMapOf("helper.md" to "helper","unused.md" to "other");val (before,original)=fixture(sources)
        val candidates=original.candidates.toMutableList();val hashes=original.sourceHashes.toMutableMap();val facts=original.copy(candidates=candidates,sourceHashes=hashes)
        val context=context();val model=TestDebugChoices();val choice=model.offer(context,before,facts,"opaque-candidate",TestSourceSelection.NAME_FILTER)
        sources["helper.md"]="changed";candidates.clear();hashes.clear()
        val now=before.copy(request=before.request.copy(sources=mapOf("helper.md" to "helper","unused.md" to "other")))
        val body=model.take(choice,context,now,ready,supported)
        assertEquals("helper",body.getJSONObject("analysis").getJSONObject("sources").getString("helper.md"));assertEquals("opaque-candidate",body.getString("candidate_id"))
    }

    @Test fun dynamicDeclarationRequiresExplicitContainingScope(){
        val (before,facts)=fixture();val dynamic=facts.copy(candidates=facts.candidates.map{it.copy(nameFilter=null,confidence="dynamic")});val context=context();val model=TestDebugChoices()
        refuses{model.offer(context,before,dynamic,"opaque-candidate",TestSourceSelection.NAME_FILTER)};assertNull(model.current)
        val choice=model.offer(context,before,dynamic,"opaque-candidate",TestSourceSelection.CONTAINING_SCOPE)
        assertEquals("containing_scope",model.take(choice,context,before,ready,supported).getJSONObject("selection").getString("kind"))
        refuses{model.offer(context,before,facts,"unknown",TestSourceSelection.NAME_FILTER)}
        refuses{model.offer(context,before,facts.copy(version=2),"opaque-candidate",TestSourceSelection.NAME_FILTER)}
    }
}
</ui:copy>

## Construction and verification status

On 2026-11-16 the final full Android production/test Kotlin compilation passed. All nine focused `TestDebugTest` methods executed with zero skips: the original six choice checks, exact plan/receipt descriptor and contributor checks, dedicated transport cleanup/outcome checks, and a delayed valid HTTP plan that cannot revive after dismissal/reopening.

The actual `NativeDebugTest.liveSourceAdjacentPytestDebugPreservesEditorAndRetainsSelection` then passed separately for physical `test_choice.py` (2.395 seconds) and authored `test_doc.md` (2.488 seconds), each with zero skips. The maintained fixture startup verified that the physical input remained plain and independent of the authored output. Each run used the real source index and existing gutter inspection callback, provider plan and dedicated engine/debugpy transport; a user breakpoint paused the selected `TestChoice::test_selected` family, evaluation returned 41, Continue reached process exit zero, and the sibling sentinel remained absent after completion. The same editor, selection, scroll and native redo history survived an actual earlier edit/undo. Retained identity and process outcome were checked after the floating reading closed.

These checks execute native controller and adapter paths, not physical Compose gutter input or an accessibility walkthrough. Other provider support, discovered case verdicts, device keyboard/IME and accessibility acceptance remain unverified.

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/TestDebug.kt"><ui:paste select="#test-debug-android-policy"/></ui:file>
<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/TestDebugTest.kt"><ui:paste select="#test-debug-android-witness"/></ui:file>
</ui:doc>
