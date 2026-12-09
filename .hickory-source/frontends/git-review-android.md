<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Read saved repository changes through existing menus

For maintainers changing workspace services independently of the editor renderer.

Review saved Git state independently of editor drafts. A small model owns list/diff requests and a monotonic intent: refreshing, changing sides or closing retires older replies. The UI only presents that state in the existing floating surface; no source, save, staging or history command runs during inspection. Keep staged and working-tree columns distinct and bound displayed diff text without presenting a truncated view as complete.

<ui:copy id="simple-git-review-android">
package com.hickorydocs.simple
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.horizontalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import org.json.JSONObject
import kotlinx.coroutines.launch
import kotlinx.coroutines.CancellationException
import java.net.URLEncoder

data class ReviewFile(val path:String,val from:String?,val index:String,val tree:String,val fromOutside:Boolean=false) {
 val conflicted get() = index + tree in listOf("DD", "AU", "UD", "UA", "DU", "AA", "UU")
 val staged get() = !conflicted && index !in listOf(" ", "?", "!")
}
data class ReviewChanges(val repository:Boolean,val branch:String?,val files:List<ReviewFile>, val candidate:CommitCandidate?=null, val repositoryRoot:Boolean?=null)
data class CommitCandidate(val token:String, val headMessage:String?, val canPush:Boolean)
data class ReviewDiff(val path:String,val diff:String,val binary:Boolean)
fun reviewChanges(raw: JSONObject): ReviewChanges {
 val rows = raw.getJSONArray("files")
 val candidate = raw.optJSONObject("candidate")?.let {
    CommitCandidate(it.getString("token"), if (it.isNull("head_message")) null else it.getString("head_message"), it.getBoolean("can_push"))
 }
 return ReviewChanges(raw.getBoolean("repository"), if (raw.isNull("branch")) null else raw.getString("branch"),
    (0 until rows.length()).map {
        val row = rows.getJSONObject(it)
        ReviewFile(row.getString("path"), if (row.isNull("from")) null else row.getString("from"),
            row.getString("index"), row.getString("tree"), row.optBoolean("from_outside_workspace"))
    }, candidate, if (raw.has("repository_root")) raw.getBoolean("repository_root") else null)
}

fun reviewIndexPaths(file:ReviewFile,unstage:Boolean):List<String> {
 val rename=(if(unstage)file.index else file.tree)=="R"
 check(!rename||file.from!=null&&!file.fromOutside){"Open the repository root to change this complete rename. No index request was sent."}
 return (if(rename)listOf(file.from!!,file.path)else listOf(file.path)).distinct()
}
class GitReviewModel {
 var indexPending by mutableStateOf(false);var needsRefresh by mutableStateOf(false)
 var files by mutableStateOf<List<ReviewFile>>(emptyList());var branch by mutableStateOf("");var selected by mutableStateOf<String?>(null);var staged by mutableStateOf(false);var detail by mutableStateOf("");var notice by mutableStateOf("");var loading by mutableStateOf(false);var page by mutableIntStateOf(0)
 var candidate by mutableStateOf<CommitCandidate?>(null)
 var needsRoot by mutableStateOf(false)
 var message by mutableStateOf("")
 var amend by mutableStateOf(false)
    private set
 val canPublish get() = !indexPending && !loading && !needsRefresh && candidate != null && files.none { it.conflicted }
 val canCommit get() = canPublish && if (amend) candidate?.headMessage != null else files.any { it.staged }
 fun changeAmend(value: Boolean) {
    amend = value
    if (value && message.isBlank()) message = candidate?.headMessage.orEmpty()
 }
 private var ticket=0L
 fun close(){ticket++;loading=false}
 suspend fun refresh(load:suspend ()->ReviewChanges){val id=++ticket;loading=true;files=emptyList();candidate=null;needsRoot=false;branch="";selected=null;detail="";notice="Reading saved Git state…"
  try{val value=load();if(ticket!=id)return;files=value.files;candidate=value.candidate;needsRoot=value.repository&&value.repositoryRoot==false;if(!indexPending)needsRefresh=false;branch=value.branch.orEmpty();page=0;notice=if(value.repository)"Saved Git state · unsaved editor drafts are not included." else "This workspace is not a Git repository."}catch(error:CancellationException){throw error}catch(error:Exception){if(ticket==id)notice=error.message ?: "Cannot read Git changes. Refresh and retry."}finally{if(ticket==id)loading=false}
 }
 suspend fun select(path:String,staged:Boolean,load:suspend (String,Boolean)->ReviewDiff){if(indexPending||files.none{it.path==path})return;val id=++ticket;selected=path;this.staged=staged;detail="";loading=true;notice="Reading saved diff…"
  try{val value=load(path,staged);if(ticket!=id)return;check(value.path==path){"Diff identity changed. Refresh repository changes."};detail=value.diff.take(200000);notice=if(value.binary)"Binary change · text comparison unavailable." else if(value.diff.length>200000)"First 200,000 characters shown. Use Terminal for the complete diff." else if(value.diff.isEmpty())"No changes on this side." else "Captured Git diff · refresh after external changes."}catch(error:CancellationException){throw error}catch(error:Exception){if(ticket==id)notice=error.message ?: "Cannot read this diff. Refresh and retry."}finally{if(ticket==id)loading=false}
 }
 suspend fun changeIndex(path:String,unstage:Boolean,write:suspend (List<String>,Boolean)->Boolean,load:suspend ()->ReviewChanges){
  if(indexPending)return;if(needsRefresh){notice="Refresh Git state before another index action.";return};val file=files.firstOrNull{it.path==path} ?: return
  val paths=try{reviewIndexPaths(file,unstage)}catch(error:Exception){notice=error.message.orEmpty();return}
  val id=++ticket;indexPending=true;needsRefresh=true;loading=false;notice=if(unstage)"Unstaging saved paths…" else "Staging saved paths…"
  try{check(write(paths,unstage)){"Index operation was not confirmed."};if(ticket!=id)return;indexPending=false;refresh(load);if(ticket==id+1&&!needsRefresh)notice=if(unstage)"Saved paths unstaged. Editor drafts retained." else "Saved paths staged. Review the staged side before committing."}catch(error:CancellationException){throw error}catch(error:Exception){if(ticket==id)notice="Index result not confirmed: ${error.message}. Refresh Git state before retrying."}finally{indexPending=false}
 }

 suspend fun draft(load: suspend (String, Boolean) -> String) {
    val reviewed = candidate ?: return
    if (!canCommit) return
    val id = ++ticket
    val original = message
    indexPending = true
    notice = "Drafting from the saved Git patch…"
    try {
        val suggestion = load(reviewed.token, amend)
        if (ticket != id) return
        if (message == original) message = suggestion
        notice = "Review the suggested message before committing."
    } catch (error: CancellationException) {
        throw error
    } catch (error: Exception) {
        if (ticket == id) notice = error.message ?: "Could not draft a commit message."
    } finally {
        indexPending = false
    }
 }

 suspend fun publish(pushOnly: Boolean, push: Boolean, write: suspend (String, String, Boolean, Boolean) -> String,
                     load: suspend () -> ReviewChanges) {
    val reviewed = candidate ?: return
    if (!canPublish || (push && !reviewed.canPush)) return
    if (if (pushOnly) reviewed.headMessage == null else !canCommit || message.isBlank()) return
    val id = ++ticket
    indexPending = true
    needsRefresh = true
    notice = if (pushOnly) "Pushing the current branch…" else "Running Git commit and its hooks…"
    try {
        val outcome = write(reviewed.token, message, amend, push)
        if (ticket != id) return
        if (!pushOnly) { message = ""; amend = false }
        indexPending = false
        refresh(load)
        if (ticket == id + 1) notice = outcome + if (needsRefresh) " Refresh Git state before another action." else ""
    } catch (error: CancellationException) {
        throw error
    } catch (error: Exception) {
        if (ticket == id) notice = "${error.message ?: "Git operation was not confirmed."} Refresh Git state before retrying."
    } finally {
        indexPending = false
    }
 }

}
</ui:copy>

## Change the saved index only after an explicit action

Stage and unstage use the selected saved path, never an editor draft. A rename selects both workspace-local names; an old name outside this workspace refuses before dispatch. One mutation may run at a time. Do not replay a failed or unconfirmed write: retain a refresh requirement until a successful read after the mutation settles. Closing retires presentation replies while Git retains authority over any request already sent. Re-read saved state after a confirmed operation. A newer inspection keeps its own request identity.

## Present the captured reading without moving code

Keep the diff side controls disabled while a staging request is pending. Selecting an old row would otherwise retire the request before it can refresh the index. The close action can still retire the presentation.

Render commit controls in the dockable pane. Keep the existing floating view
for Repository changes. Run writes in workspace scope so a docking change or
tab switch does not cancel an already submitted operation. Native checkboxes reflect the staged index. The message stays in the workspace review model through a close and reopen. Paging limits the visible file list; staged and working-tree buttons select an explicit side. Keep saved Git state visibly separate from unsaved editor drafts, preserve code focus on close and retire pending requests when the surface disappears. Diff text stays selectable and never becomes an editor mutation.

<ui:copy id="simple-git-review-android-view">
@Composable fun GitReviewView(workspace:Workspace, commitPane:Boolean=false){
 val engine=workspace.engine;val model=workspace.gitReview;val scope=rememberCoroutineScope()
 suspend fun refresh(){if(engine==null){model.notice="Connect to a workspace server first.";return};model.refresh{reviewChanges(engine.request("GET","/api/git/changes?commit=true"))}}
 suspend fun select(path:String,staged:Boolean){if(engine==null)return;model.select(path,staged){value,index->val raw=engine.request("GET","/api/git/diff?path=${URLEncoder.encode(value,"UTF-8")}&staged=$index");ReviewDiff(raw.getString("path"),raw.getString("diff"),raw.getBoolean("binary"))}}
 suspend fun changeIndex(path:String,unstage:Boolean){if(engine==null)return;model.changeIndex(path,unstage,write={paths,index->engine.request("POST",if(index)"/api/git/unstage" else "/api/git/stage",JSONObject().put("paths",org.json.JSONArray(paths))).getBoolean("ok")},load={reviewChanges(engine.request("GET","/api/git/changes?commit=true"))})}
 suspend fun draft() {
    if (engine == null) return
    val agent = workspace.agent
    val provider = agent.provider
    val selectedModel = agent.model
    val effort = agent.effort
    model.draft { token, amend ->
        engine.request("POST", "/api/git/commit-message", JSONObject()
            .put("expected", token).put("amend", amend).put("provider", provider)
            .put("model", selectedModel).put("effort", effort)).getString("message")
    }
 }
 suspend fun publish(pushOnly: Boolean = false, push: Boolean = false) {
    if (engine == null) return
    model.publish(pushOnly, push, write = { token, message, amend, shouldPush ->
        if (pushOnly) {
            check(engine.request("POST", "/api/git/push", JSONObject().put("expected", token)).getBoolean("ok")) { "Push was not confirmed." }
            "Branch pushed."
        } else {
            val result = engine.request("POST", "/api/git/commit", JSONObject()
                .put("expected", token).put("message", message).put("amend", amend).put("push", shouldPush))
            check(result.getString("sha").isNotEmpty()) { "Commit was not confirmed." }
            val short = result.getString("short")
            val published = result.optJSONObject("push")
            when {
                published?.optBoolean("ok") == true -> "Committed $short and pushed."
                shouldPush -> "Committed $short locally. Push was not confirmed. ${published?.optString("error").orEmpty()}"
                else -> "Committed $short."
            }
        }
    }, load = { reviewChanges(engine.request("GET", "/api/git/changes?commit=true")) })
 }
 LaunchedEffect(engine, commitPane){if(!model.indexPending) refresh()}
 val bounds = if (commitPane) Modifier.fillMaxSize().semantics { contentDescription = "Commit pane" }
     else Modifier.widthIn(max=680.dp).heightIn(max=620.dp)
 Column(bounds.padding(16.dp).verticalScroll(rememberScrollState()),verticalArrangement=Arrangement.spacedBy(8.dp)){
  Text(if (commitPane) model.branch else "Repository changes ${model.branch}",style=MaterialTheme.typography.titleMedium)
  Row{WithDisabledReason(if (model.indexPending) "A Git index update is in progress." else null) { available -> TextButton(enabled = available,onClick={scope.launch{refresh()}}){Text("Refresh")} };if (!commitPane) TextButton(enabled=!model.indexPending,onClick={workspace.showReview=false;workspace.currentBuffer?.focusSource?.invoke()}){Text("Close")}}
  Text(model.notice,fontSize=12.sp);Text("Saved working tree and index. Unsaved editor drafts are not included.",fontSize=12.sp)
  model.files.drop(model.page*20).take(20).forEach{file->
    Row(verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
        if (commitPane) Checkbox(checked = file.staged, enabled = !model.indexPending && !model.needsRefresh && !file.conflicted,
            onCheckedChange = { checked -> workspace.runCommand { changeIndex(file.path, !checked) } },
            modifier = Modifier.semantics { contentDescription = "Stage ${file.path}" })
        Text(file.from?.let{"$it → ${file.path}"} ?: file.path)
    }
    Row{WithDisabledReason(if (model.indexPending) "A Git index update is in progress." else null) { available -> TextButton(enabled = available,onClick={scope.launch{select(file.path,false)}}){Text("Working tree ${file.tree}")} };WithDisabledReason(if (model.indexPending) "A Git index update is in progress." else null) { available -> TextButton(enabled = available,onClick={scope.launch{select(file.path,true)}}){Text("Staged ${file.index}")} }}}
  Row{WithDisabledReason(if (model.page <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={model.page--}){Text("Previous")} };Text("${model.files.size} files · page ${model.page+1}");WithDisabledReason(if ((model.page+1)*20 >= model.files.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={model.page++}){Text("Next")} }}
  if(model.needsRefresh&&!model.indexPending)Text("Refresh Git state before another index action.",fontSize=12.sp)
  if (commitPane && model.needsRoot) Text("Open the repository root to review the complete index and commit.", fontSize = 12.sp)
  if (commitPane) model.candidate?.let { candidate ->
    val canCommit = model.canCommit && model.message.isNotBlank()
    OutlinedTextField(model.message, { model.message = it }, label = { Text("Commit message") },
        enabled = !model.indexPending, minLines = 3, maxLines = 5, modifier = Modifier.fillMaxWidth())
    Row(verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
        Checkbox(model.amend, model::changeAmend, enabled = !model.indexPending && candidate.headMessage != null,
            modifier = Modifier.semantics { contentDescription = "Amend last commit" })
        Text("Amend last commit")
    }
    Text("AI sends the staged patch to the selected Agent provider.", fontSize = 12.sp)
    Row {
        TextButton(enabled = model.canCommit, onClick = { workspace.runCommand { draft() } }) { Text("Draft with AI") }
        TextButton(enabled = canCommit, onClick = { workspace.runCommand { publish() } }) { Text(if (model.amend) "Amend" else "Commit") }
    }
    Row {
        TextButton(enabled = canCommit && candidate.canPush, onClick = { workspace.runCommand { publish(push = true) } }) {
            Text(if (model.amend) "Amend and Push" else "Commit and Push")
        }
        TextButton(enabled = model.canPublish && candidate.canPush && candidate.headMessage != null,
            onClick = { workspace.runCommand { publish(pushOnly = true, push = true) } }) { Text("Push") }
    }
  }
  model.selected?.let{path->GitConflictView(workspace,path);Text("$path · ${if(model.staged)"Staged" else "Working tree"}");Row{WithDisabledReason(if (model.indexPending) "A Git index update is in progress." else if (model.needsRefresh) "Refresh repository changes after the previous Git operation." else if (model.files.firstOrNull{it.path==path}?.tree == " ") "The selected file has no saved changes to stage." else null) { available -> TextButton(enabled = available,onClick={workspace.runCommand{changeIndex(path,false)}}){Text("Stage saved file")} };WithDisabledReason(if (model.indexPending) "A Git index update is in progress." else if (model.needsRefresh) "Refresh repository changes after the previous Git operation." else if (!(model.files.firstOrNull{it.path==path}?.index !in listOf(" ","?","!"))) "The selected file has no staged changes to unstage." else null) { available -> TextButton(enabled = available,onClick={workspace.runCommand{changeIndex(path,true)}}){Text("Unstage file")} }};androidx.compose.foundation.text.selection.SelectionContainer{Text(model.detail,fontFamily=FontFamily.Monospace,fontSize=12.sp,modifier=Modifier.horizontalScroll(rememberScrollState()))}}
 }
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/GitReview.kt"><ui:paste select="#simple-git-review-android"/><ui:paste select="#simple-git-review-android-view"/></ui:file>
## Reject obsolete and foreign diff replies

Hold two diff replies and release them in reverse order. The newer path and side must remain selected; closing retires a held reply. A mismatched response identity refuses before displaying its text. These are service safety witnesses, independent of popover layout and native physical input.

<ui:copy id="simple-git-review-android-tests">
package com.hickorydocs.simple
import org.junit.Test
import org.junit.Assert.*
import kotlinx.coroutines.*
class GitReviewTest {
 @Test fun commitOpensOnePaneBesideTheSourceAndRetainsItsDraft() {
    val workspace = Workspace()
    workspace.show(sourceTab("sample.py"))
    workspace.openCommitPane()
    val commit = workspace.layout.groups().single { it.tabs == listOf("commit") }
    assertEquals(commit.id, workspace.focused)
    assertTrue(workspace.layout.groups().any { it.active == "sample.py" })
    assertTrue(workspace.layout.groups().any { it.active == "files" })
    assertEquals(SourceTabIdentity.Source("commit"), tabIdentity(sourceTab("commit")))
    workspace.gitReview.message = "Draft message"
    workspace.openCommitPane()
    assertEquals(listOf(commit.id), workspace.layout.groups().filter { "commit" in it.tabs }.map { it.id })
    workspace.close("commit")
    workspace.openCommitPane()
    assertEquals("Draft message", workspace.gitReview.message)
 }

 @Test fun latestSideAndClosedRepliesRetainTheirOwnIdentity()=runBlocking {
  val model=GitReviewModel();model.refresh{ReviewChanges(true,"main",listOf("a.py","b.py").map{ReviewFile(it,null,"M","M")})}
  val held=CompletableDeferred<ReviewDiff>();val first=async(start=CoroutineStart.UNDISPATCHED){model.select("a.py",false){_,_->held.await()}}
  model.select("b.py",true){path,_->ReviewDiff(path,"new staged",false)};held.complete(ReviewDiff("a.py","obsolete",false));first.await()
  assertEquals("b.py",model.selected);assertTrue(model.staged);assertEquals("new staged",model.detail)
  val late=CompletableDeferred<ReviewDiff>();val closed=async(start=CoroutineStart.UNDISPATCHED){model.select("a.py",false){_,_->late.await()}};model.close();late.complete(ReviewDiff("a.py","late after close",false));closed.await();assertEquals("",model.detail)
  model.select("a.py",false){_,_->ReviewDiff("b.py","wrong source",false)};assertEquals("",model.detail);assertTrue(model.notice.contains("identity changed"))
 }
 @Test fun renameIndexActionsDoNotReplayAfterUnconfirmedResults()=runBlocking {
  val model=GitReviewModel();val file=ReviewFile("new.py","old.py","R","M");val calls=mutableListOf<List<String>>();var fail=false
  suspend fun load()=ReviewChanges(true,null,listOf(file))
  suspend fun write(paths:List<String>,unstage:Boolean):Boolean{calls.add(paths);if(fail)error("connection ended");return true}
  model.refresh(::load);model.changeIndex("new.py",true,::write,::load);assertEquals(listOf(listOf("old.py","new.py")),calls);assertFalse(model.needsRefresh)
  fail=true;model.changeIndex("new.py",false,::write,::load);assertEquals(2,calls.size);assertTrue(model.needsRefresh);model.changeIndex("new.py",false,::write,::load);assertEquals(2,calls.size)
  model.refresh(::load);fail=false;model.changeIndex("new.py",false,::write,::load);assertEquals(3,calls.size);assertFalse(model.needsRefresh)
  assertTrue(runCatching{reviewIndexPaths(file.copy(fromOutside=true),true)}.isFailure)
 }

 @Test fun pendingIndexWriteSurvivesCloseAndRequiresAReadAfterSettlement()=runBlocking {
  val model=GitReviewModel();val pending=CompletableDeferred<Boolean>();var calls=0
  suspend fun load()=ReviewChanges(true,null,listOf(ReviewFile("a.py",null," ","M")))
  model.refresh(::load);val write=async(start=CoroutineStart.UNDISPATCHED){model.changeIndex("a.py",false,{_,_->calls++;pending.await()},::load)}
  model.close();model.refresh(::load);assertTrue(model.indexPending);assertTrue(model.needsRefresh);model.changeIndex("a.py",false,{_,_->calls++;true},::load);assertEquals(1,calls)
  pending.complete(true);write.await();assertFalse(model.indexPending);assertTrue(model.needsRefresh);model.refresh(::load);assertFalse(model.needsRefresh)
 }

}
</ui:copy>

<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/GitReviewTest.kt"><ui:paste select="#simple-git-review-android-tests"/></ui:file>
</ui:doc>
