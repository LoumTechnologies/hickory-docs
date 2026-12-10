<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Launch a native Compose workspace

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The activity retains a ViewModel across recreation. A development launch supplies
`hickory_api_origin` and can include `hickory_open_file`, a workspace-relative
path. Give both to the ViewModel before composing the UI. It owns the first
connection and open so activity recreation cannot cancel the text read or replay
the launch over a live editor. A failed connection leaves manual Connect
available. System back refuses to discard unsaved buffers.

See the [workspace connection and open](Workspace.kt.md) and the
[loopback startup witness](../../../../../test/java/com/hickorydocs/simple/ParityTest.kt.md).

File commands act on the connected workspace: path entry opens a file or directory, New Tab keeps an unnamed buffer, and Save As exclusively creates a new destination before a hash-checked write. Existing destinations are never overwritten by Save As. Save All visits each named buffer; unnamed drafts ask for a path and failed saves retain their original edits. Refresh observes the tree without replacing open buffers.

The Edit menu shows diagnostic counts and background analysis progress. Anchor
both reports to that menu so opening either leaves the active pane in place.
The View menu reads workspace notices and the focused document's status.

Opening Move releases the workspace editor's text focus so its separate
dialog can take keyboard input. Android can otherwise leave Gboard targeting
the previous editor after the dialog displays a caret. Releasing focus
preserves the editor's buffer and layout.

Android Back or outside dismissal of Construction reading closes the dialog
through the same visibility flag as its Close button. This leaves the existing
editor's text focus alone.

The Edit menu offers selection commands only while the active editor holds a
current group. Before dispatch, check that the same editor still owns that
source and selection revision. The actions can therefore live in the menu
without covering the first source lines.

Android applies appearance changes to the existing Activity. Update the system
bar icon contrast with the Compose palette so the status and navigation icons
remain readable when that Activity stays mounted.

Android opens against an existing host. Return to the same Welcome screen
after losing a window claim and offer the known folder through Open Folder.
Ask for an address when someone chooses Open Remote Folder. An intent with a
known host still connects immediately, and a readable startup preview uses the
editor pane while its session is being confirmed.

Android uses the connected server's folder tree in a Material dialog. Only an
explicit confirmation changes the displayed Files scope. A new window may
offer its originating server in Welcome, while connection and ownership still
require an explicit action and a successful server claim.

Resolve appearance above the workspace so Material chrome, system bar icons and
the source editor use the same mode. Keep the preference in the activity
composition and update it from shared preferences in all open windows.

The File menu and welcome screen share creation commands. A connected
project request carries the workspace epoch and chosen parent, including
requests from a Files row. Completing a server connection continues an
explicit New Project request in the same activity.

<ui:copy id="simple-d8c991adb6-0">
package com.hickorydocs.simple

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.clickable
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.key.*
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.view.WindowCompat
import androidx.lifecycle.lifecycleScope
import kotlinx.coroutines.launch
import org.json.JSONArray
import org.json.JSONObject

private enum class WorkspaceAppearance(val label: String) {
    SYSTEM("System"), LIGHT("Light"), DARK("Dark");

    companion object {
        fun fromPreference(value: String?) = entries.firstOrNull { it.name == value } ?: SYSTEM
    }
}

internal val LocalWorkspaceDark = compositionLocalOf { false }

class MainActivity : ComponentActivity() {
    private val workspace: Workspace by viewModels()

    override fun onResume() {
        super.onResume()
        lifecycleScope.launch { workspace.refreshCurrentSource() }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        workspace.exclusiveWindow = true
        workspace.connectFromLaunch(
            intent.getStringExtra("hickory_api_origin"),
            intent.getStringExtra("hickory_open_file"),
        )
        val appearancePreferences = getSharedPreferences("workspace", MODE_PRIVATE)
        setContent {
            var desktopLayout by remember { mutableStateOf(appearancePreferences.getBoolean("desktopLayout", false)) }
            var appearance by remember {
                mutableStateOf(WorkspaceAppearance.fromPreference(appearancePreferences.getString("appearance", null)))
            }
            DisposableEffect(appearancePreferences) {
                val listener = android.content.SharedPreferences.OnSharedPreferenceChangeListener { prefs, key ->
                    if (key == "appearance") appearance = WorkspaceAppearance.fromPreference(prefs.getString(key, null))
                    if (key == "desktopLayout") desktopLayout = prefs.getBoolean(key, false)
                }
                appearancePreferences.registerOnSharedPreferenceChangeListener(listener)
                onDispose { appearancePreferences.unregisterOnSharedPreferenceChangeListener(listener) }
            }
            val dark = when (appearance) {
                WorkspaceAppearance.SYSTEM -> isSystemInDarkTheme()
                WorkspaceAppearance.LIGHT -> false
                WorkspaceAppearance.DARK -> true
            }
            SideEffect {
                val insets = WindowCompat.getInsetsController(window, window.decorView)
                insets.isAppearanceLightStatusBars = !dark
                insets.isAppearanceLightNavigationBars = !dark
            }
            MaterialTheme(colorScheme = if (dark) darkColorScheme() else lightColorScheme()) {
                CompositionLocalProvider(LocalWorkspaceDark provides dark) {
                    Surface {
                        SimpleWorkspace(workspace, intent.getStringExtra("hickory_suggested_origin"), appearance,
                            onAppearance = { appearancePreferences.edit().putString("appearance", it.name).apply() },
                            desktopLayout = desktopLayout,
                            onDesktopLayout = { appearancePreferences.edit().putBoolean("desktopLayout", it).apply() },
                        )
                    }
                }
            }
        }
    }
}
@OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
@Composable private fun SimpleWorkspace(
    workspace: Workspace,
    suggestedServer: String?,
    appearance: WorkspaceAppearance,
    onAppearance: (WorkspaceAppearance) -> Unit,
    desktopLayout: Boolean,
    onDesktopLayout: (Boolean) -> Unit,
) {
    ObserveSimpleAgent(workspace)
    val filesDrawer = rememberDrawerState(DrawerValue.Closed)
    var connection by remember { mutableStateOf(false) }
    var connectionError by remember { mutableStateOf("") }
    var projectAfterConnection by remember { mutableStateOf(false) }
    val showServerConnection = { projectAfterConnection = false; connectionError = ""; connection = true }
    val scope = rememberCoroutineScope()
    val projectEngine = workspace.engine
    val projectWorkspace = projectEngine?.sourceWorkspaceID
    val projectEpoch = workspace.sourceNavigationEpoch
    val newProjectFolder = workspace.providerProjectRequest?.takeIf { it.first == projectEpoch }?.second
    val newFileCommands = setOf("file.new", "file.newProject", "file.window")
    var directoryPicker by remember(workspace.engine, workspace.windowConnectionLost) { mutableStateOf<String?>(null) }
    val folderOrigin = workspace.engine?.origin?.toString() ?: suggestedServer
    val openDirectory: () -> Unit = {
        if (!workspace.connecting) {
            if (workspace.engine != null && !workspace.windowConnectionLost) {
                directoryPicker = workspace.directoryScope.takeIf { workspace.workspaceFolder(it) != null }.orEmpty()
            } else if (folderOrigin != null) {
                workspace.address = folderOrigin
                scope.launch { workspace.connect() }
            } else {
                showServerConnection()
            }
        }
    }
    val workspaceFocus = LocalFocusManager.current
    val moveOpen = workspace.changes.mode == "entryMove"
    LaunchedEffect(moveOpen) {
        if (moveOpen) workspaceFocus.clearFocus(force = true)
    }
    LaunchedEffect(workspace){workspace.editorRecovery.captureLoop(workspace)}
    val context = androidx.compose.ui.platform.LocalContext.current
    val descriptors=remember {runCatching {context.assets.open("commands.json").bufferedReader().use {commandDescriptors(it.readText())}}.getOrDefault(emptyList())}
    val enterRules = remember(context.assets) { SimpleEnterRules.load(context.assets) }
    val commands = workspace.commands(descriptors, mapOf(
        "file.connect" to showServerConnection,
        "file.directory" to openDirectory,
        "file.newProject" to {
            if (projectWorkspace != null && !workspace.windowConnectionLost) {
                workspace.requestProject(workspace.directoryScope)
            } else if (!workspace.connecting) {
                showServerConnection()
                projectAfterConnection = true
            }
        },
        "file.window" to {
            context.startActivity(Intent(context, MainActivity::class.java)
                .putExtra("hickory_suggested_origin", workspace.engine?.origin?.toString() ?: suggestedServer)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_DOCUMENT or Intent.FLAG_ACTIVITY_MULTIPLE_TASK))
        },
    ), enterRules).let { available ->
        if (desktopLayout) available
        else available.filter { it.id !in listOf("view.files", "view.toggleFiles", "view.splitRight", "view.splitBelow", "view.move") } +
            WorkspaceCommand("view.files", "Files", "View", null) { scope.launch { filesDrawer.open() } }
    }
    LaunchedEffect(workspace.engine) {
        if (workspace.engine != null) connection = false
    }
    val editorPreferences = remember(context) { context.getSharedPreferences("editor", android.content.Context.MODE_PRIVATE) }
    var sansProse by remember(editorPreferences) { mutableStateOf(editorPreferences.getString("proseFont", null) == "sans") }
    var studio by remember(editorPreferences) { mutableStateOf(editorPreferences.getBoolean("studioPalette", false)) }
    DisposableEffect(editorPreferences) {
        val listener = android.content.SharedPreferences.OnSharedPreferenceChangeListener { prefs, key ->
            if (key == "studioPalette") studio = prefs.getBoolean(key, false)
            if (key == "proseFont") sansProse = prefs.getString(key, null) == "sans"
        }
        editorPreferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { editorPreferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    BackHandler(workspace.hasUnsavedChanges) { workspace.status = "Save your documents before leaving this workspace." }
    Column(Modifier.fillMaxSize().safeDrawingPadding().imePadding().onPreviewKeyEvent {
        if (workspace.windowConnectionLost) false
        else if(it.type==KeyEventType.KeyDown&&it.key==Key.P&&(it.isCtrlPressed||it.isMetaPressed)) {workspace.showEverywhere=true;true}
        else if (workspace.active == "terminal") false
        else if (it.type == KeyEventType.KeyDown && it.key == Key.S && (it.isCtrlPressed || it.isMetaPressed)) {
            scope.launch { workspace.save() }; true
        } else if (it.type == KeyEventType.KeyDown && it.key == Key.Slash &&
            !it.isShiftPressed && !it.isAltPressed && (it.isCtrlPressed || it.isMetaPressed)) {
            val command = commands.find { command -> command.id == "editor.toggleLineComment" && command.reason == null }
            command?.run?.invoke()
            command != null
        } else if (it.type == KeyEventType.KeyDown && it.key == Key.F && (it.isCtrlPressed || it.isMetaPressed)) {
            workspace.currentBuffer?.showFind = true; workspace.currentBuffer != null
        } else if (it.type == KeyEventType.KeyDown && it.key == Key.Escape && workspace.currentBuffer?.showFind == true) {
            workspace.currentBuffer?.closeFind(); true
        } else false
    }) {
        Row(Modifier.fillMaxWidth().height(32.dp)) {
            CommandMenu("File", commands.filter {
                it.group == "File" && (!workspace.windowConnectionLost || it.id in newFileCommands || it.id in setOf("file.connect", "file.directory"))
            }.sortedBy { it.id !in newFileCommands }, separatorAfter = newFileCommands.size)
            if (!workspace.windowConnectionLost) {
                val editCommands = commands.filter { it.group == "Edit" }.map { command ->
                    when {
                        command.id == "workspace.problems" -> command.copy(label = "Problems (${workspace.problems.size + workspace.buildProblems.size})")
                        command.id == "workspace.analysis" && workspace.analysis.running ->
                            command.copy(label = "Workspace analysis · ${workspace.analysis.completed}/${workspace.analysis.scope.files.size}")
                        else -> command
                    }
                }
                val elementBuffer = workspace.currentBuffer
                val insertElement = WorkspaceCommand("editor.insertElement", "Insert element…", "Edit",
                    if (elementBuffer?.canAuthorElements == true) null else "Open an editable Markdown document.") {
                    if (elementBuffer?.openElementForm() == false) workspace.status = "Finish typing and choose a single selection before inserting."
                }
                CommandMenu("Edit", editCommands + insertElement + multipleSelectionCommands(workspace), extraItems = {
                    DropdownMenuItem(text = { Text(if (studio) "Use Classic editor theme" else "Use Studio editor theme") },
                        onClick = { editorPreferences.edit().putBoolean("studioPalette", !studio).apply() })
                    Text("Markdown prose font", modifier = Modifier.padding(horizontal = 12.dp))
                    for ((sans, label) in listOf(false to "Serif", true to "System sans-serif")) {
                        DropdownMenuItem(text = { Text((if (sans == sansProse) "✓ " else "") + label) },
                            onClick = { editorPreferences.edit().putString("proseFont", if (sans) "sans" else "serif").apply() })
                    }
                }, overlays = {
                    DropdownMenu(expanded = workspace.showAnalysis, onDismissRequest = { workspace.showAnalysis = false }) {
                        WorkspaceAnalysisView(workspace)
                    }
                    DropdownMenu(expanded = workspace.showProblems, onDismissRequest = { workspace.showProblems = false }) {
                        WorkspaceProblemsView(workspace)
                    }
                })
                val viewCommands = commands.filter { it.group == "View" }.toMutableList()
                workspace.active?.takeIf { desktopLayout || it != "files" }?.let { tab ->
                    val label = if (tab in workspace.pinnedTabs) "Unpin active tab" else "Pin active tab"
                    viewCommands += WorkspaceCommand("view.pin", label, "View", null) { workspace.togglePin(tab) }
                }
                viewCommands += WorkspaceCommand("view.layout", if (desktopLayout) "Use mobile layout" else "Use desktop layout", "View", null) {
                    if (filesDrawer.isOpen) scope.launch { filesDrawer.close() }
                    onDesktopLayout(!desktopLayout)
                }
                CommandMenu("View", viewCommands, extraItems = {
                    HorizontalDivider()
                    Column(Modifier.widthIn(max = 300.dp).padding(horizontal = 12.dp, vertical = 6.dp)) {
                        if (workspace.status.isNotEmpty()) Text(workspace.status)
                        workspace.currentBuffer?.let { buffer ->
                            Text("${buffer.file.name} · ${editorSaveState(buffer)}")
                            Text(editorPosition(buffer))
                            val notice = buffer.language?.completionNotice.orEmpty().ifEmpty { buffer.snippets.notice }
                            if (notice.isNotEmpty()) Text(notice)
                        }
                        if (BuildConfig.DEV_BUILD_STAMP.isNotEmpty()) {
                            DevBuildStatus(BuildConfig.DEV_BUILD_STAMP, workspace.engine)
                        }
                    }
                })
            }
            Spacer(Modifier.weight(1f))
            AppearanceMenu(appearance, onAppearance)
        }
        HorizontalDivider()
        Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = androidx.compose.ui.Alignment.Center) {
            if (!workspace.windowConnectionLost && (workspace.engine != null || workspace.currentBuffer != null)) {
                CompositionLocalProvider(LocalIDEEditorPalette provides ideEditorPalette(studio), LocalSansMarkdownProse provides sansProse) {
                    WorkspacePaneObservation(workspace)
                    if (desktopLayout) Pane(workspace, workspace.layout.rootID)
                    else MobilePane(workspace, filesDrawer)
                }
            } else {
                Column(Modifier.padding(24.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
                    if (workspace.connecting) {
                        Text("Opening folder…")
                    } else {
                        Text("Welcome to Hickory Docs", style = MaterialTheme.typography.headlineMedium,
                            modifier = Modifier.semantics { heading() })
                        if (folderOrigin != null) Button(onClick = openDirectory) { Text("Open Folder") }
                        Button(onClick = showServerConnection) { Text("Open Remote Folder…") }
                        commands.filter { it.id in newFileCommands }.forEach { command ->
                            Button(onClick = command.run, enabled = command.reason == null) { Text(command.label) }
                        }
                        if (workspace.status.isNotEmpty()) Text(workspace.status, fontSize = 12.sp)
                    }
                }
            }
        }
    }
    if (newProjectFolder != null && projectEngine != null && projectWorkspace != null && !workspace.windowConnectionLost) {
        fun currentProjectWorkspace() = workspace.engine === projectEngine &&
            projectEngine.sourceWorkspaceID == projectWorkspace &&
            workspace.sourceNavigationEpoch == projectEpoch && !workspace.windowConnectionLost
        NewProjectDialog(
            projectEngine, newProjectFolder, ::currentProjectWorkspace,
            close = { workspace.providerProjectRequest = null; workspace.currentBuffer?.focusSource?.invoke() },
            started = { id ->
                workspace.providerProjectRequest = null
                workspace.terminal.id = id
                workspace.terminal.error = ""
                workspace.show("terminal")
                workspace.runCommand {
                    while (currentProjectWorkspace()) {
                        kotlinx.coroutines.delay(750)
                        if (!currentProjectWorkspace()) break
                        try {
                            val result = projectEngine.request("GET", "/api/scaffold/result?session=$id")
                            if (!currentProjectWorkspace()) break
                            when (result.getString("state")) {
                                "running" -> continue
                                "committed" -> workspace.refresh()
                            }
                        } catch (cancelled: kotlinx.coroutines.CancellationException) {
                            throw cancelled
                        } catch (_: Exception) {
                            if (currentProjectWorkspace()) workspace.status = "Could not read the project creation result. See Terminal."
                        }
                        break
                    }
                }
            },
        )
    }
    directoryPicker?.let { folder ->
        val children = workspace.workspaceFolder(folder)
        AlertDialog(
            onDismissRequest = { directoryPicker = null },
            title = { Text("Open Directory") },
            text = {
                Column {
                    Text(folder.ifEmpty { "Workspace root" })
                    TextButton(enabled = folder.isNotEmpty(), onClick = { directoryPicker = folder.substringBeforeLast('/', "") }) {
                        Text("Up one folder")
                    }
                    key(folder) {
                        Column(Modifier.heightIn(max = 240.dp).verticalScroll(rememberScrollState())) {
                            children.orEmpty().filter { it.dir }.forEach { child ->
                                TextButton(onClick = { directoryPicker = child.path }) { Text(child.name) }
                            }
                        }
                    }
                    if (children == null) Text("This folder is no longer listed. Choose another folder.")
                }
            },
            confirmButton = {
                TextButton(enabled = children != null, onClick = {
                    workspace.openWorkspaceFolder(folder)
                    directoryPicker = null
                }) { Text("Open this folder") }
            },
            dismissButton = { TextButton(onClick = { directoryPicker = null }) { Text("Cancel") } },
        )
    }
    if (workspace.fileCommand != null) AlertDialog(onDismissRequest = { workspace.cancelFileCommand() }, title = { Text(workspace.fileCommand ?: "File") }, text = {
        Column { Text(if (workspace.isCreatingFolderChild) "Enter an unused child name." else "Enter a path in the connected workspace. Save As requires an unused path.", fontSize = 12.sp)
            OutlinedTextField(workspace.filePath, { workspace.filePath = it }, label = { Text(if (workspace.isCreatingFolderChild) "Name" else "Workspace path") }, singleLine = true)
            if (workspace.isCreatingFolderChild && workspace.folderCreationError.isNotEmpty()) Text(workspace.folderCreationError, color = MaterialTheme.colorScheme.error)
        }
    }, confirmButton = { TextButton(onClick = { scope.launch { workspace.performFileCommand() } }) { Text("OK") } }, dismissButton = { TextButton(onClick = { workspace.cancelFileCommand() }) { Text("Cancel") } })
    workspace.performanceRequest?.let { request ->
        workspace.engine?.let { engine ->
            key(engine, request) {
                PerformanceProfilesView(workspace, engine, request) {
                    if (workspace.performanceRequest === request) {
                        workspace.performanceRequest = null
                        workspace.currentBuffer?.focusSource?.invoke()
                    }
                }
            }
        }
    }
    if(workspace.showCoverage) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showCoverage=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {SimpleCoverageView(workspace)}}
    if(workspace.editorRecovery.showing) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.editorRecovery.close();workspace.currentBuffer?.focusSource?.invoke()}) {Surface {EditorRecoveryView(workspace)}}
    if(workspace.showRecovery) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showRecovery=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {SourceRecoveryView(workspace)}}
    if(workspace.agentProposals.showing) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.agentProposals.close();workspace.currentBuffer?.focusSource?.invoke()}) {Surface {AgentProposalView(workspace)}}
    if(workspace.showConstruction) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showConstruction=false}) {Surface {ConstructionReadingView(workspace)}}
    if(workspace.showAttribution) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showAttribution=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {GitAttributionView(workspace,workspace.gitAttribution)}}
    if(workspace.showHistory) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showHistory=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {GitHistoryView(workspace)}}
    if(workspace.showReview) androidx.compose.ui.window.Dialog(onDismissRequest={if(!workspace.gitReview.indexPending){workspace.showReview=false;workspace.currentBuffer?.focusSource?.invoke()}}) {Surface {GitReviewView(workspace)}}
    if(workspace.sourceHistory.showing) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.sourceHistory.close();workspace.currentBuffer?.focusSource?.invoke()}) {Surface {SourceHistoryView(workspace)}}
    if(workspace.showTemplates) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showTemplates=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {SourceTemplatesView(workspace)}}
    if(workspace.showTests) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showTests=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {TestSourcesView(workspace)}}
    if(workspace.showEverywhere) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.showEverywhere=false;workspace.currentBuffer?.focusSource?.invoke()}) {Surface {SearchEverywhereView(workspace,commands)}}
    if (workspace.changes.mode != null) androidx.compose.ui.window.Dialog(onDismissRequest={workspace.changes.close(workspace)}) { Surface { WorkspaceChangesView(workspace) } }
    if (workspace.showWorkspaceSearch) androidx.compose.ui.window.Dialog(onDismissRequest = { workspace.showWorkspaceSearch = false; workspace.search.revision = java.util.UUID.randomUUID(); workspace.currentBuffer?.focusSource?.invoke() }) { Surface { WorkspaceSearchView(workspace) } }
    if (connection) {
        val pendingReason = if (workspace.connecting) "A connection attempt is in progress." else null
        val connectReason = pendingReason ?: if (workspace.address.isBlank()) "Enter the workspace server address." else null
        AlertDialog(
            onDismissRequest = { connection = false },
            title = { Text("Connect to a Workspace Server") },
            text = {
                Column {
                    WithDisabledReason(pendingReason) { available ->
                        OutlinedTextField(
                            workspace.address, { workspace.address = it },
                            label = { Text("Workspace server address") },
                            placeholder = { Text("https://server:port") },
                            enabled = available, singleLine = true,
                        )
                    }
                    if (connectionError.isNotEmpty()) Text(connectionError, fontSize = 12.sp)
                }
            },
            confirmButton = {
                WithDisabledReason(connectReason) { available ->
                    TextButton(enabled = available, onClick = {
                        connectionError = ""
                        workspace.address = workspace.address.trim()
                        scope.launch {
                            if (workspace.connect()) {
                                connection = false
                                if (projectAfterConnection) {
                                    projectAfterConnection = false
                                    workspace.requestProject(workspace.directoryScope)
                                }
                            } else connectionError = workspace.status
                        }
                    }) { Text("Connect") }
                }
            },
            dismissButton = { TextButton(onClick = { connection = false }) { Text("Cancel") } },
        )
    }
}
@Composable private fun AppearanceMenu(
    appearance: WorkspaceAppearance,
    onAppearance: (WorkspaceAppearance) -> Unit,
) {
    var expanded by remember { mutableStateOf(false) }
    Box {
        IconButton(onClick = { expanded = true }, modifier = Modifier.semantics {
            contentDescription = "Appearance"
            stateDescription = appearance.label
        }) { Text("◐", fontSize = 19.sp) }
        DropdownMenu(expanded, onDismissRequest = { expanded = false }) {
            WorkspaceAppearance.entries.forEach { mode ->
                DropdownMenuItem(
                    text = { Text(mode.label) },
                    trailingIcon = if (mode == appearance) { { Text("✓") } } else null,
                    modifier = Modifier.semantics { selected = mode == appearance },
                    onClick = { expanded = false; onAppearance(mode) },
                )
            }
        }
    }
}

@Composable private fun CommandMenu(
    label: String,
    commands: List<WorkspaceCommand>,
    extraItems: @Composable () -> Unit = {},
    overlays: @Composable () -> Unit = {},
    separatorAfter: Int? = null,
) {
    var expanded by remember { mutableStateOf(false) }
    Box {
        TextButton(onClick = { expanded = true }, contentPadding = PaddingValues(horizontal = 8.dp, vertical = 0.dp)) { Text(label, fontSize = 13.sp) }
        DropdownMenu(expanded, { expanded = false }) {
            commands.forEachIndexed { index, command ->
                if (index == separatorAfter) HorizontalDivider()
                WithDisabledReason(command.reason) { available ->
                    DropdownMenuItem(
                        text = { Text(command.label) },
                        enabled = available,
                        onClick = { expanded = false; command.run() },
                    )
                }
            }
            extraItems()
        }
        overlays()
    }
}

private fun multipleSelectionCommands(workspace: Workspace): List<WorkspaceCommand> {
    val buffer = workspace.currentBuffer ?: return emptyList()
    // Opening a menu needs no document read when there are no selection edits.
    if (buffer.multiRanges.size < 2) return emptyList()
    val source = buffer.multiSource ?: return emptyList()
    if (!buffer.matchesSource(source)) return emptyList()
    val revision = buffer.multiSelectionRevision
    fun current() = workspace.currentBuffer === buffer && buffer.multiSelectionRevision == revision &&
        buffer.multiSource == source && buffer.matchesSource(source)
    return listOf(
        WorkspaceCommand("editor.editSelections", "Edit selections", "Edit", null) {
            if (current()) buffer.showMulti = true
        },
        WorkspaceCommand("editor.clearSelections", "Clear selections", "Edit", null) {
            if (current()) buffer.clearMulti()
        },
    )
}

@Composable private fun WorkspaceProblemsView(workspace: Workspace) {
    val scope = rememberCoroutineScope()
    var query by remember { mutableStateOf("") }; var page by remember { mutableStateOf(0) }
    val received = workspace.problems
    val reports = received.filter { (it.path + " " + it.message).contains(query, ignoreCase = true) }
    val buildReports = workspace.buildProblems.filter {
        (it.path + " " + it.code + " " + it.message).contains(query, ignoreCase = true) ||
            it.generatedLocation?.path?.contains(query, ignoreCase = true) == true
    }
    var buildLimit by remember(query) { mutableStateOf(100) }
    val last = maxOf(0, (reports.size + 99) / 100 - 1); val selected = minOf(page, last)
    Column(Modifier.widthIn(min = 260.dp, max = 380.dp).heightIn(max = 420.dp).verticalScroll(rememberScrollState()).padding(8.dp)) {
        Text("Problems", fontSize = 16.sp)
        Text("Language-provider reports · ${received.count { it.current }} current locations", fontSize = 11.sp)
        val buffer = workspace.currentBuffer
        if (buffer == null) {
            Text("Open a source file to see its diagnostic status.", fontSize = 12.sp)
        } else {
            Text("${buffer.file.name} · ${buffer.file.language ?: "Unclassified source"}", fontSize = 12.sp)
            val language = buffer.language
            Text(when {
                language == null -> "No language session is attached to this file."
                language.status.startsWith("Language services unavailable") -> language.status
                received.any { it.path == buffer.file.path && it.current } -> "Provider locations match the current file text."
                language.versionedEmptyDiagnostics == buffer.text -> "The provider reported zero problems for the current file text."
                else -> "No source-bound diagnostic report for the current file text."
            }, fontSize = 12.sp)
        }
        OutlinedTextField(query, { query = it; page = 0 }, label = { Text("Filter problems") }, singleLine = true)
        workspace.buildProblemsNotice?.let { notice ->
            Text("Build reports", fontSize = 14.sp)
            Text(notice, fontSize = 11.sp)
            for (report in buildReports.take(buildLimit)) {
                val label = "${report.path}:${report.line} · ${report.code} ${report.message}"
                if (report.sourceHash == null) Text(label, fontSize = 12.sp)
                else TextButton(onClick = { scope.launch { workspace.openBuildProblem(report) } }) {
                    Text(label, fontSize = 12.sp)
                }
                report.generatedLocation?.let { output ->
                    TextButton(enabled = output.sourceHash != null,
                        onClick = { scope.launch { workspace.openBuildProblem(report, generated = true) } }) {
                        Text("Generated at ${output.path}:${output.line}:${output.column}", fontSize = 12.sp)
                    }
                }
            }
            if (buildReports.size > buildLimit) TextButton(onClick = { buildLimit += 100 }) { Text("Show more build reports") }
        }
        if (reports.isEmpty() && buildReports.isEmpty()) Text(if (query.isEmpty()) "No workspace problems have been reported." else "No received reports match the filter.", fontSize = 12.sp)
        for (problem in reports.drop(selected * 100).take(100)) {
            WithDisabledReason(if (!(problem.current)) "Refresh workspace problems before opening this stale diagnostic." else null) { available -> TextButton(enabled = available, onClick = { scope.launch { workspace.openProblem(problem) } }) { Text(problem.path + " · " + problem.message, fontSize = 12.sp) } }
            if (!problem.current) {
                Text("Source location stale or unversioned.", fontSize = 11.sp)
                TextButton(onClick = { scope.launch { workspace.openProblem(problem, precise = false) } }) { Text("Open file") }
            }
        }
        if (last > 0) Row {
            WithDisabledReason(if (selected <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available, onClick = { page = selected - 1 }) { Text("Previous results") } }
            Text("${selected + 1}/${last + 1}")
            WithDisabledReason(if (selected >= last) "You’re on the last page." else null) { available -> TextButton(enabled = available, onClick = { page = selected + 1 }) { Text("Next results") } }
        }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

Observe build identity in a coroutine keyed to the engine connection. Compose
discards that observation when the engine changes. The dropdown expands over
the editor and gives the full identities with explicit dirty-state labels.

<ui:copy id="dev-android-status-view">

@Composable private fun DevBuildStatus(ui: String, engine: Engine?) {
    var reading by remember(engine) { mutableStateOf<org.json.JSONObject?>(null) }
    var verdict by remember(engine) { mutableStateOf("Checking") }
    LaunchedEffect(engine, ui) {
        if (engine == null) {
            verdict = "Backend unknown"
            return@LaunchedEffect
        }
        val query = ui.replace('+', '~')
        while (true) {
            val result = try {
                engine.request("GET", "/api/dev-build?ui=$query")
            } catch (cancelled: kotlinx.coroutines.CancellationException) {
                throw cancelled
            } catch (_: Exception) {
                null
            }
            reading = result
            verdict = result?.optString("verdict", "Backend unknown") ?: "Backend unknown"
            kotlinx.coroutines.delay(5000)
        }
    }
    val short = if (ui == "unknown") "?" else ui.take(8) + if (ui.endsWith("+")) "+" else ""
    fun describe(stamp: String?): String = when {
        stamp.isNullOrEmpty() || stamp == "unknown" -> "unknown"
        stamp.endsWith("+") -> stamp.dropLast(1) + " · uncommitted changes"
        else -> stamp + " · clean"
    }
    Text("Development build · $verdict · $short")
    Text("UI · ${describe(ui)}")
    Text("Backend · ${describe(reading?.optString("backend"))}")
    Text("Engine checkout · ${describe(reading?.optString("checkout"))}")
}
</ui:copy>

## Preview and launch a project from its installed provider

The File menu dialog reads toolchain and template metadata on demand.
A field edit retires the displayed preview. Creation uses the reviewed
parameters and hands the receipt to the existing Terminal pane. The Files
refresh waits for a committed receipt from the same workspace.

<ui:copy id="android-provider-project-dialog">
@Composable private fun NewProjectDialog(
    engine: Engine, openFolder: String, current: () -> Boolean, close: () -> Unit, started: (String) -> Unit,
) {
    val scope = rememberCoroutineScope()
    var toolchain by remember { mutableStateOf("") }
    var catalog by remember { mutableStateOf<JSONObject?>(null) }
    var template by remember { mutableStateOf("") }
    var language by remember { mutableStateOf("") }
    var detail by remember { mutableStateOf<JSONObject?>(null) }
    var name by remember { mutableStateOf("") }
    var folder by remember { mutableStateOf("") }
    var location by remember { mutableStateOf("") }
    var values by remember { mutableStateOf<Map<String, String>>(emptyMap()) }
    var initialize by remember { mutableStateOf(false) }
    var preview by remember { mutableStateOf<Pair<JSONObject, JSONObject>?>(null) }
    var busy by remember { mutableStateOf(false) }
    var failure by remember { mutableStateOf("") }

    fun rows(value: JSONObject?, key: String): List<JSONObject> =
        value?.optJSONArray(key)?.let { array -> List(array.length(), array::getJSONObject) }.orEmpty()
    fun strings(value: JSONObject?, key: String): List<String> =
        value?.optJSONArray(key)?.let { array -> List(array.length(), array::getString) }.orEmpty()
    fun defaultLanguage(row: JSONObject?) =
        row?.takeUnless { it.isNull("default_language") }?.optString("default_language")
            ?: strings(row, "languages").firstOrNull().orEmpty()

    LaunchedEffect(toolchain, openFolder) {
        catalog = null
        detail = null
        failure = ""
        val query = if (toolchain.isEmpty()) "auto=true"
            else "toolchain=" + java.net.URLEncoder.encode(toolchain, "UTF-8")
        // Let the host resolve the Files folder in its own filesystem.
        val folderQuery = if (openFolder.isEmpty()) ""
            else "&folder=" + java.net.URLEncoder.encode(openFolder, "UTF-8")
        try {
            val result = engine.request("GET", "/api/scaffold/templates?$query$folderQuery")
            if (!current()) return@LaunchedEffect
            val first = rows(result, "templates").firstOrNull()
            template = strings(first, "short_names").firstOrNull().orEmpty()
            language = defaultLanguage(first)
            if (location.isEmpty()) location = result.getString("location")
            catalog = result
        } catch (cancelled: kotlinx.coroutines.CancellationException) {
            throw cancelled
        } catch (error: Exception) {
            if (current()) failure = error.message ?: "Could not read project templates."
        }
    }
    LaunchedEffect(catalog, template, language) {
        detail = null
        values = emptyMap()
        val kind = catalog?.getString("kind") ?: return@LaunchedEffect
        if (template.isEmpty()) return@LaunchedEffect
        failure = ""
        fun arg(value: String) = java.net.URLEncoder.encode(value, "UTF-8")
        try {
            val result = engine.request("GET", "/api/scaffold/options?template=${arg(template)}&language=${arg(language)}&toolchain=${arg(kind)}")
            if (current()) detail = result
        } catch (cancelled: kotlinx.coroutines.CancellationException) {
            throw cancelled
        } catch (error: Exception) {
            if (current()) failure = error.message ?: "Could not read template options."
        }
    }

    val selected = rows(catalog, "templates").firstOrNull { strings(it, "short_names").firstOrNull() == template }
    val report = preview?.second
    val canCreate = report?.let {
        !it.isNull("repository") || !it.isNull("needs_repository") && initialize
    } == true
    fun revise(change: () -> Unit) {
        preview = null
        failure = ""
        change()
    }
    val output = (if (catalog?.optBoolean("separate_output") == true) folder else name).trim()
    fun submit() {
        val installed = catalog ?: return
        val selectedTemplate = selected ?: return
        val templateDetail = detail ?: return
        if (busy || name.isBlank() || output.isEmpty() || location.isBlank() || !current()) return
        val options = JSONArray()
        for (option in rows(templateDetail, "options")) {
            val flag = option.getString("flag")
            val value = values[flag]?.takeUnless { it.isEmpty() } ?: continue
            val parameter = JSONObject().put("flag", flag)
            if (option.optString("kind") != "bool" || value != "true") parameter.put("value", value)
            options.put(parameter)
        }
        val spec = JSONObject().put("toolchain", installed.getString("kind"))
            .put("template", template).put("title", selectedTemplate.getString("name"))
            .put("language", language.takeUnless { it.isEmpty() } ?: JSONObject.NULL)
            .put("name", name.trim()).put("output", output).put("location", location.trim())
            .put("image", installed.getString("image")).put("options", options)
            .put("init_repository", false).put("open", "none")
        val approved = preview?.first?.takeIf { canCreate }
        busy = true
        failure = ""
        scope.launch {
            try {
                if (approved != null) {
                    val create = JSONObject(approved.toString())
                        .put("init_repository", report?.isNull("needs_repository") == false && initialize)
                    val id = engine.startProjectScaffold(create)
                    if (current()) started(id)
                } else {
                    val result = engine.request("POST", "/api/scaffold/preview", spec)
                    if (current()) preview = spec to result
                }
            } catch (cancelled: kotlinx.coroutines.CancellationException) {
                throw cancelled
            } catch (error: Exception) {
                if (current()) {
                    preview = null
                    failure = error.message ?: "Could not prepare the project."
                }
            } finally {
                busy = false
            }
        }
    }

    AlertDialog(
        onDismissRequest = { if (!busy) close() },
        title = { Text("New Project") },
        text = {
            Column(Modifier.heightIn(max = 420.dp).verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                if (failure.isNotEmpty()) Text(failure)
                if (catalog == null && failure.isEmpty()) Text("Reading project templates…")
                catalog?.let { installed ->
                    val tools = rows(installed, "toolchains")
                    if (tools.size > 1) ScaffoldChoiceField("Toolchain", installed.getString("kind"),
                        tools.map { it.getString("id") to it.getString("label") }, !busy) { choice ->
                        if (choice != installed.getString("kind")) revise { toolchain = choice; catalog = null }
                    }
                    ScaffoldChoiceField("Template", template, rows(installed, "templates").mapNotNull { row ->
                        strings(row, "short_names").firstOrNull()?.let { it to row.getString("name") }
                    }, !busy) { choice ->
                        if (choice != template) revise {
                            detail = null
                            template = choice
                            language = defaultLanguage(rows(installed, "templates").firstOrNull {
                                strings(it, "short_names").firstOrNull() == choice
                            })
                        }
                    }
                    val languages = strings(selected, "languages")
                    if (languages.isNotEmpty()) ScaffoldChoiceField("Language", language, languages.map { it to it }, !busy) {
                        if (it != language) revise { detail = null; language = it }
                    }
                    OutlinedTextField(name, { revise { name = it } },
                        label = { Text(installed.optString("name_label", "Project name")) },
                        enabled = !busy, singleLine = true)
                    if (installed.optBoolean("separate_output")) {
                        OutlinedTextField(folder, { revise { folder = it } },
                            label = { Text("Project folder") }, enabled = !busy, singleLine = true)
                    }
                    OutlinedTextField(location, { revise { location = it; initialize = false } }, label = { Text("Parent folder") },
                        enabled = !busy, singleLine = true)
                    if (detail == null && failure.isEmpty()) Text("Reading template options…")
                    var expanded by remember { mutableStateOf(false) }
                    val options = rows(detail, "options")
                    if (options.isNotEmpty()) {
                        TextButton(onClick = { expanded = !expanded }) { Text("Template options") }
                        if (expanded) options.forEach { option ->
                            val flag = option.getString("flag")
                            val value = values[flag].orEmpty()
                            val choices = when (option.getString("kind")) {
                                "choice" -> rows(option, "choices").map { it.getString("value") }
                                "bool" -> if (installed.getString("kind") == "dotnet") listOf("true", "false") else listOf("true")
                                else -> emptyList()
                            }
                            val change: (String) -> Unit = { next -> revise { values = values + (flag to next) } }
                            val default = option.takeUnless { it.isNull("default") }?.optString("default").orEmpty()
                            if (choices.isNotEmpty()) ScaffoldChoiceField(flag, value,
                                listOf("" to (if (default.isBlank()) "Default" else "Default ($default)")) +
                                    choices.map { it to it }, !busy, change)
                            else OutlinedTextField(value, change, label = { Text(flag) }, enabled = !busy,
                                placeholder = { Text(default) }, singleLine = true)
                        }
                    }
                    if (report?.isNull("needs_repository") == false) {
                        Row {
                            Checkbox(initialize, { initialize = it }, enabled = !busy)
                            Text("Initialize a Git repository in the parent folder", Modifier.padding(top = 12.dp))
                        }
                    }
                    report?.let {
                        if (!it.isNull("problem")) Text(it.getString("problem"))
                        Text(it.optString("folder", it.getString("output")))
                        Text(it.getString("command"), fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace)
                        var message by remember { mutableStateOf(false) }
                        TextButton(onClick = { message = !message }) { Text("Commit message") }
                        if (message) Text(it.getString("message"))
                    }
                }
            }
        },
        confirmButton = {
            TextButton(enabled = !busy && detail != null && name.isNotBlank() && output.isNotEmpty() && location.isNotBlank() &&
                (preview == null || canCreate), onClick = ::submit) {
                Text(if (canCreate) "Create and commit" else "Preview project")
            }
        },
        dismissButton = { TextButton(enabled = !busy, onClick = close) { Text("Cancel") } },
    )
}

@Composable private fun ScaffoldChoiceField(
    label: String, value: String, choices: List<Pair<String, String>>, available: Boolean, change: (String) -> Unit,
) {
    var expanded by remember { mutableStateOf(false) }
    Box {
        TextButton(enabled = available, onClick = { expanded = true }) {
            Text("$label · ${choices.firstOrNull { it.first == value }?.second ?: value}")
        }
        DropdownMenu(expanded, { expanded = false }) {
            choices.forEach { (id, title) ->
                DropdownMenuItem(text = { Text(title) }, onClick = { expanded = false; change(id) })
            }
        }
    }
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/MainActivity.kt"><ui:paste select="#simple-d8c991adb6-0"/><ui:paste select="#dev-android-status-view"/><ui:paste select="#android-provider-project-dialog"/></ui:file>

</ui:doc>
