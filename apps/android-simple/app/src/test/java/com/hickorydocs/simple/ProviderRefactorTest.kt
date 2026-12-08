package com.hickorydocs.simple
import org.junit.Test
import org.junit.Assert.*
import kotlinx.coroutines.*
import androidx.compose.ui.text.TextRange
import org.json.JSONArray
class ProviderRefactorTest {
 @Test fun genuineExtractAndGenerationKeepDirtyEditorAndHistory()=runBlocking {
  val origin=System.getenv("HICKORY_REFACTOR_ORIGIN");org.junit.Assume.assumeNotNull(origin);val root=java.io.File(System.getenv("HICKORY_REFACTOR_WORKSPACE")?:error("Owned fixture required"));check(java.io.File(root,".hickory-refactor-fixture").readText()=="owned-refactor-v1\n");val artifacts=java.io.File(System.getenv("HICKORY_REFACTOR_ARTIFACTS")?:error("Owned artifacts required"));val cases=JSONArray(java.io.File(root,".hickory-refactor-cases.json").readText());val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default);val w=Workspace(scope);val engine=Engine(origin!!);w.engine=engine;val (_,tree)=engine.files();w.rootFiles=tree
  try{for(i in 0 until cases.length()){
   val item=cases.getJSONObject(i);val path=item.getString("path");val source=item.getString("source");val selected=item.getString("selection");val title=item.getString("title");val b=w.loadBuffer(tree.first{it.path==path});w.show(path);val state=b.state;val scroll=b.sourceScroll;b.state.edit{replace(length,length,"// retained dirty\n")};b.advanceSourceRevision();val draft=b.text;assertEquals(source+"// retained dirty\n",draft);val start=draft.indexOf(selected);b.state.edit{selection=TextRange(start,start+selected.length)};val selection=b.state.selection
   val descriptors=commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use{it.readText()});val command=w.commands(descriptors).first{it.id==item.optString("command","symbol.actions")};assertNull(command.reason);command.run();withTimeout(30000){while(w.changes.choices.none{it.optString("title")==title}){w.changes.prepare(w);if(w.changes.choices.none{it.optString("title")==title})delay(50)}};w.changes.choose(w.changes.choices.indexOfFirst{it.optString("title")==title},w);if(item.has("resources"))assertNotNull(w.resourceChanges.notice,w.resourceChanges.review)else assertNotNull(w.changes.notice,w.changes.plan);assertEquals(draft,b.text);assertEquals(selection,b.state.selection);assertEquals(source,java.io.File(root,path).readText());if(item.has("created"))assertFalse(java.io.File(root,item.getString("created")).exists());if(item.has("resources"))w.resourceChanges.apply(w)else w.changes.apply(w);val changed=b.text;assertTrue(w.changes.notice,changed.contains(item.getString("expected")));assertTrue(changed.contains("// retained dirty"));java.io.File(artifacts,path).writeText(changed);w.changes.open("undo",w);if(item.has("resources")){withTimeout(30000){while(w.resourceChanges.review==null)delay(20)};w.resourceChanges.apply(w)};assertEquals(draft,b.text);if(item.has("created")){assertFalse(java.io.File(root,item.getString("created")).exists());assertEquals(source,java.io.File(root,path).readText())};w.changes.open("redo",w);if(item.has("resources")){withTimeout(30000){while(w.resourceChanges.review==null)delay(20)};w.resourceChanges.apply(w)};assertEquals(changed,b.text);w.changes.close(w);assertSame(state,b.state);assertSame(scroll,b.sourceScroll);if(!item.has("resources"))assertEquals(source,java.io.File(root,path).readText());if(item.has("created")){val created=item.getString("created");java.io.File(artifacts,created).writeText(w.buffers[created]?.text?:error("Created editor missing"))}
   if (item.optString("command") == "symbol.organizeImports") {
    w.changes.open("undo", w)
    assertEquals(draft, b.text)
    command.run()
    withTimeout(30000) {
     while(w.changes.choices.none { it.optString("title") == title }) {
      w.changes.prepare(w)
      if(w.changes.choices.none { it.optString("title") == title }) delay(50)
     }
    }
    w.changes.choose(w.changes.choices.indexOfFirst { it.optString("title") == title }, w)
    assertNotNull(w.changes.notice, w.changes.plan)
    b.state.edit { replace(length, length, "!") }
    b.advanceSourceRevision()
    w.changes.apply(w)
    assertTrue(w.changes.notice, w.changes.notice.contains("changed. Prepare again."))
    assertEquals(draft + "!", b.text)
    assertSame(state, b.state)
    assertSame(scroll, b.sourceScroll)
    assertArrayEquals(source.toByteArray(Charsets.UTF_8), java.io.File(root, path).readBytes())
    w.changes.close(w)
   }
  }}finally{w.buffers.values.forEach{it.language?.close()};scope.cancel()}
 }
}
