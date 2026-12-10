<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Render tabs and recursive splits in Compose

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Use one recursive FileRows tree with the workspace as its synthetic root row.
Its root-relative address is empty, not the workspace's display name. A
secondary pointer press or long press opens the menu for that exact directory;
selecting a child creation action expands that directory and uses the shared
workspace name prompt.

Tab strips are drag sources and targets. Their fixed height prevents content reflow. A remembered drop target consults the current workspace instead of capturing a stale layout snapshot.

Pair each tab surface with its Material foreground. A theme change can switch
the active and inactive tab labels and close controls without resizing the strip.
Recreate each tab's drawing nodes when the palette changes. The tab strip's
scroll position and the editor live outside that palette-keyed subtree.

The minimap reserves forty units beside the text rather than overlaying readable lines. Its navigation changes scroll, never saved bytes. Language controls float over the editor and do not reflow it. Browser capabilities use the existing LSP client and its snapshot guards; native semantic results use the real backend channel, with a labeled local preview when unavailable. Native styling does not replace text, preserving the platform undo and selection model. Preview coloring skips very large files instead of delaying readable text indefinitely.

A custom tab MIME type keeps a center drop from being treated as text insertion by the editor. Content-edge nodes accept platform drags without installing pointer gestures over the editor. Left/right strips own the corners, matching the shared normalized edge rule. A half-pane preview is drawn behind the drop zones only while targeted. Docking revalidates current layout membership and focuses the newly created group only on success.

Tab and strip drop targets share one validator and insertion command. A tab supplies an insert-before anchor; the strip supplies no anchor and appends. Target callbacks draw an overlay marker without changing widths. RememberUpdatedState keeps platform drag callbacks attached to the current composition. Only internally labeled tab drags with a live tab identity are accepted.

Reserve a small blank slot at the end of the strip even when tabs overflow, so append remains reachable by horizontal scrolling. It is always present and does not resize during a drag.

Detect indentation from nonblank source lines before inserting Tab: prefer the observed whitespace kind, infer the space unit from its common divisor, and advance partial indentation to the next stop. The edit stays on the native permission, composition and undo path.

## Preserve whitespace through native input

Enter carries only the leading whitespace before the caret and preserves the local
LF or CRLF convention. It does not strip existing trailing whitespace or guess
language syntax from a brace that might be prose or a literal. Backspace in a
space-only prefix retreats to the previous inferred indentation stop; tabs, text,
selections, composition and multiple cursors retain their existing editing paths.
Use native edit transactions so undo remains the platform's responsibility.
Android applies this policy in the input transformation, covering software input
as well as hardware keys. Hidden-source checks precede these transformations.

Indentation inference samples at most 200 initial lines and 16,384 characters.
Keep that work bounded now that Backspace can request the same policy as Tab;
large-file keystrokes must not repeatedly split the entire document. The sample
is a heuristic, not authoritative formatter configuration.

## Move through identifiers without replacing native editing

Keep Ctrl and Alt/Option independent, persisted editor preferences. Platform default
leaves the key with the host; custom movement touches only the document selection,
including read-only documents. Whole identifiers include underscores; pieces stop
at underscore gaps, camel-case transitions, acronym endings and number runs. Shift
retains the anchor so reversing direction contracts a selection before extending it.
Only the adjacent logical line is scanned; no parser, language service or document
rebuild runs for these arrows. Composition and unrelated modifier combinations stay
with the native editor. This is logical source movement, not visual bidi navigation;
platform default remains available for native linguistic and visual navigation.
Settings live in existing menus, keeping readable text spatially stable.

Smart Enter delegates to the [shared indentation mechanism](../../../../../../../../../smart-enter.md), then
applies one ordinary edit and its proposed caret. The complete replacement range,
including whitespace before an existing closer, passes the same hidden-source,
composition and permission checks as other edits. Changing the persisted Enter
mode affects open editors; the platform retains its own undo transaction.

The phone view reads tab addresses from their existing pane groups and sends a
selection back to that group. The modal drawer reuses Files, and opening it
leaves pane content in place. The desktop and mobile bars give pinned headers
a bounded region outside the horizontally scrolling row. Long labels truncate
inside their header so they cannot take the width reserved for scrolling.

<ui:copy id="simple-0d1e071614-0">
package com.hickorydocs.simple

import android.graphics.Paint
import android.graphics.Typeface
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.relocation.BringIntoViewRequester
import androidx.compose.foundation.relocation.bringIntoViewRequester
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asAndroidPath
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import android.content.ClipData
import android.content.ClipDescription
import androidx.compose.foundation.*
import androidx.compose.foundation.draganddrop.dragAndDropSource
import androidx.compose.foundation.draganddrop.dragAndDropTarget
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.waitForUpOrCancellation
import androidx.compose.foundation.text.input.InputTransformation
import androidx.compose.foundation.text.input.OutputTransformation
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.geometry.Offset
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.ui.text.input.TextFieldValue
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.draw.drawWithContent
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.draganddrop.*
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.Alignment
import androidx.compose.ui.text.TextRange
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.input.key.*
import androidx.compose.ui.input.pointer.PointerEventPass
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.input.pointer.isSecondaryPressed
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.TextLayoutResult
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalViewConfiguration
import androidx.compose.ui.platform.ViewConfiguration
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.input.KeyboardCapitalization
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.ensureActive
import org.json.JSONArray
import org.json.JSONObject

// The workspace chooses the palette. Compose and the bounded Android view
// share the same preference and follow the system mode independently of it.
internal class IDEEditorPalette(private val colors: List<androidx.compose.ui.graphics.Color>) {
    val background get() = colors[0]
    val foreground get() = colors[1]
    val gutter get() = colors[2]
    val selection get() = colors[3]

    fun token(kind: String) = colors[when (kind.removePrefix("syntax-")) {
        "keyword", "modifier" -> 4
        "string", "regexp" -> 5
        "number", "enumMember" -> 6
        "comment" -> 7
        "function", "method" -> 8
        "type", "class", "struct", "interface", "enum" -> 9
        else -> 10
    }]
}

private val classicLight = ideEditorPalette(0xffffff, 0x202020, 0x666666, 0xadd6ff, 0x0000b8, 0xa31515, 0x08785b, 0x387033, 0x795e26, 0x267269, 0x005a88)
private val classicDark = ideEditorPalette(0x1e1e1e, 0xd4d4d4, 0xa0a0a0, 0x264f78, 0x569cd6, 0xce9178, 0xb5cea8, 0x83a672, 0xdcdcaa, 0x4ec9b0, 0x9cdcfe)
private val studioLight = ideEditorPalette(0xf6f8fa, 0x24292f, 0x57606a, 0xc7dbf4, 0x8125a1, 0x174c8c, 0x15613b, 0x57606a, 0x634390, 0x185f79, 0x0757a1)
private val studioDark = ideEditorPalette(0x202632, 0xe2e8f0, 0xa5b1c2, 0x3d4d70, 0xd8a8fc, 0xa5d6ff, 0x8bdab0, 0xa5b1c2, 0xc4b5fd, 0x7dd3fc, 0xa3befa)

private fun ideEditorPalette(vararg rgb: Int) =
    IDEEditorPalette(rgb.map { androidx.compose.ui.graphics.Color(it or 0xff000000.toInt()) })

internal val LocalIDEEditorPalette = compositionLocalOf { classicLight }
internal val LocalSansMarkdownProse = compositionLocalOf { false }

internal fun isMarkdownSource(path: String) =
    path.substringAfterLast('.', "").equals("md", ignoreCase = true) ||
        path.substringAfterLast('.', "").equals("markdown", ignoreCase = true)

internal fun markdownProseFamily(sans: Boolean) = if (sans) FontFamily.SansSerif else FontFamily.Serif

@Composable internal fun ideEditorPalette(studio: Boolean): IDEEditorPalette {
    val dark = LocalWorkspaceDark.current
    return if (studio) {
        if (dark) studioDark else studioLight
    } else {
        if (dark) classicDark else classicLight
    }
}

private const val TAB_MIME = "application/vnd.hickorydocs.tab"

@Composable private fun tabDropTarget(workspace: Workspace, group: String, before: String?, targeted: (Boolean) -> Unit): DragAndDropTarget {
    val latestTargeted by rememberUpdatedState(targeted)
    return remember(workspace, group, before) { object : DragAndDropTarget {
        override fun onEntered(event: DragAndDropEvent) { latestTargeted(true) }
        override fun onExited(event: DragAndDropEvent) { latestTargeted(false) }
        override fun onEnded(event: DragAndDropEvent) { latestTargeted(false) }
        override fun onDrop(event: DragAndDropEvent): Boolean {
            latestTargeted(false)
            val clip = event.toAndroidDragEvent().clipData ?: return false
            if (clip.itemCount != 1 || !clip.description.hasMimeType(TAB_MIME) || clip.description.label?.toString() != "hickory-tab") return false
            val tab = clip.getItemAt(0).text?.toString() ?: return false
            return workspace.adoptTabLayout(workspace.layout.move(tab, group, before), group)
        }
    } }
}
@OptIn(ExperimentalFoundationApi::class)
@Composable private fun Modifier.resizeGrip(horizontal: Boolean, onDrag: (Offset) -> Unit): Modifier {
    val latestDrag by rememberUpdatedState(onDrag)
    var dragging by remember { mutableStateOf(false) }
    val idle = MaterialTheme.colorScheme.outlineVariant
    val dots = MaterialTheme.colorScheme.onSurfaceVariant
    val active = androidx.compose.ui.graphics.Color(0xff1687ff)
    val cursor = if (horizontal) android.view.PointerIcon.TYPE_HORIZONTAL_DOUBLE_ARROW
        else android.view.PointerIcon.TYPE_VERTICAL_DOUBLE_ARROW
    return pointerHoverIcon(PointerIcon(cursor))
        .drawWithContent {
            drawRect(if (dragging) active else idle)
            for (dot in -1..1) {
                val offset = dot * 4.dp.toPx()
                drawCircle(if (dragging) androidx.compose.ui.graphics.Color.White else dots, 1.dp.toPx(),
                    center + if (horizontal) Offset(0f, offset) else Offset(offset, 0f))
            }
            drawContent()
        }
        .pointerInput(horizontal) {
            detectDragGestures(
                onDragStart = { dragging = true },
                onDragEnd = { dragging = false },
                onDragCancel = { dragging = false },
            ) { change, amount ->
                change.consume()
                latestDrag(amount)
            }
        }
}

@Composable internal fun WorkspacePaneObservation(workspace: Workspace) {
    LaunchedEffect(workspace.sourceNavigationEpoch, workspace.engine) {
        val epoch = workspace.sourceNavigationEpoch
        while (true) {
            workspace.readFileGitChanges(epoch)
            kotlinx.coroutines.delay(5000)
        }
    }
    val clipboardContext=androidx.compose.ui.platform.LocalContext.current.applicationContext
    androidx.compose.runtime.SideEffect{workspace.engine?.let{engine->if(engine.snippetClipboardReader==null)engine.snippetClipboardReader={val manager=clipboardContext.getSystemService(android.content.Context.CLIPBOARD_SERVICE) as? android.content.ClipboardManager;manager?.primaryClip?.let{clip->if(clip.itemCount>0)clip.getItemAt(0).text?.toString() else null}}}}
}

@Composable internal fun MobilePane(workspace: Workspace, drawer: DrawerState) {
    val groups = workspace.layout.groups()
    val destinations = groups.flatMap { group -> group.tabs.filter { it != "files" }.map { it to group.id } }
    val active = workspace.active
    LaunchedEffect(active) {
        if (active == "files") {
            groups.firstOrNull { it.active != null && it.active != "files" }?.let { workspace.focused = it.id }
        }
    }
    val scope = rememberCoroutineScope()
    fun dismissFiles() { scope.launch { drawer.close() } }
    androidx.activity.compose.BackHandler(drawer.isOpen) { dismissFiles() }
    ModalNavigationDrawer(
        drawerState = drawer,
        gesturesEnabled = drawer.isOpen,
        drawerContent = {
            val width = androidx.compose.ui.platform.LocalConfiguration.current.screenWidthDp.dp
            ModalDrawerSheet(modifier = Modifier.width(minOf(width * .85f, 352.dp))) {
                Row(Modifier.fillMaxWidth().padding(start = 16.dp), verticalAlignment = Alignment.CenterVertically) {
                    Text("Files", Modifier.weight(1f).semantics { heading() }, style = MaterialTheme.typography.titleMedium)
                    TextButton(onClick = { dismissFiles() }, modifier = Modifier.semantics { contentDescription = "Close Files" }) { Text("×") }
                }
                HorizontalDivider()
                PaneContent(workspace, "files", workspace.focused, onOpenFile = { file ->
                    dismissFiles()
                    scope.launch { workspace.open(file) }
                })
            }
        },
    ) {
        Column(Modifier.fillMaxSize()) {
            Box(Modifier.weight(1f).fillMaxWidth()) {
                PaneContent(workspace, active?.takeUnless { it == "files" }, workspace.focused, compact = true)
            }
            HorizontalDivider()
            Row(Modifier.fillMaxWidth().height(48.dp).background(MaterialTheme.colorScheme.surfaceContainer)) {
                TextButton(onClick = { scope.launch { drawer.open() } }, modifier = Modifier.width(58.dp).fillMaxHeight(),
                    contentPadding = PaddingValues(0.dp)) { Text("Files") }
                BoxWithConstraints(Modifier.weight(1f).fillMaxHeight()) {
                    val pinned = destinations.filter { it.first in workspace.pinnedTabs }
                    Row(Modifier.fillMaxSize()) {
                        PinnedTabs(workspace, pinned, active, maxWidth * .6f, 48.dp)
                        Row(Modifier.weight(1f).fillMaxHeight().horizontalScroll(rememberScrollState())) {
                            destinations.filterNot { it.first in workspace.pinnedTabs }.forEach { (tab, group) ->
                                key(tab) {
                                    val reveal = remember { BringIntoViewRequester() }
                                    LaunchedEffect(active, destinations) {
                                        if (active == tab) { withFrameNanos { }; reveal.bringIntoView() }
                                    }
                                    PaneTabButton(workspace, tab, group, active, Modifier.widthIn(max = 160.dp).bringIntoViewRequester(reveal), 48.dp)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable private fun PinnedTabs(workspace: Workspace, tabs: List<Pair<String, String>>, active: String?, maxWidth: Dp, height: Dp) {
    if (tabs.isEmpty()) return
    Row(Modifier.width(minOf(maxWidth, 120.dp * tabs.size)).height(height)
        .background(MaterialTheme.colorScheme.surfaceVariant)) {
        tabs.forEach { (tab, group) ->
            key(tab) { PaneTabButton(workspace, tab, group, active, Modifier.weight(1f).semantics { stateDescription = "Pinned" }, height) }
        }
    }
}

@Composable private fun PaneTabButton(workspace: Workspace, tab: String, group: String, active: String?, modifier: Modifier, height: Dp) {
    val selected = active == tab
    Box(modifier.height(height)
        .background(if (selected) MaterialTheme.colorScheme.secondaryContainer else Color.Transparent)
        .selectable(selected, role = Role.Tab, onClick = { workspace.show(tab, group) })
        .padding(horizontal = 8.dp), contentAlignment = Alignment.Center) {
        Text(workspace.label(tab), maxLines = 1, overflow = TextOverflow.Ellipsis, fontSize = 13.sp)
    }
}

@Composable fun Pane(workspace: Workspace, id: String) {
    val node = workspace.layout.nodes[id] ?: return
    if (node.first != null && node.second != null) {
        BoxWithConstraints(Modifier.fillMaxSize()) {
            val horizontal = node.axis == "horizontal"
            val size = if (horizontal) maxWidth else maxHeight
            val hidden = workspace.collapsedFilesPane
            val firstHidden = hidden == node.first
            val secondHidden = hidden == node.second
            val gripSize = if (firstHidden || secondHidden) 0.dp else 6.dp
            val contentSize = (size - gripSize).coerceAtLeast(0.dp)
            val firstSize = when {
                firstHidden -> 0.dp
                secondHidden -> contentSize
                else -> contentSize * node.ratio.toFloat()
            }
            val firstVisibility = if (firstHidden) Modifier.clipToBounds().clearAndSetSemantics {} else Modifier
            val secondVisibility = if (secondHidden) Modifier.clipToBounds().clearAndSetSemantics {} else Modifier
            val density = androidx.compose.ui.platform.LocalDensity.current
            val pixels = with(density) { contentSize.toPx() }.coerceAtLeast(1f)
            val handle = Modifier.resizeGrip(horizontal) { amount ->
                val current = workspace.layout.nodes[id]?.ratio ?: 0.5
                workspace.layout = workspace.layout.resize(id, current + (if (horizontal) amount.x else amount.y) / pixels)
            }.semantics { contentDescription = "Resize panes"; progressBarRangeInfo = ProgressBarRangeInfo(node.ratio.toFloat(), 0.1f.. 0.9f)
                setProgress { value -> workspace.layout = workspace.layout.resize(id, value.toDouble()); true } }
            if (horizontal) Row(Modifier.fillMaxSize()) {
                Box(Modifier.width(firstSize).fillMaxHeight().then(firstVisibility)) { Pane(workspace, node.first) }
                if (gripSize > 0.dp) Box(handle.width(gripSize).fillMaxHeight())
                Box(Modifier.weight(1f).fillMaxHeight().then(secondVisibility)) { Pane(workspace, node.second) }
            } else Column(Modifier.fillMaxSize()) {
                Box(Modifier.height(firstSize).fillMaxWidth().then(firstVisibility)) { Pane(workspace, node.first) }
                if (gripSize > 0.dp) Box(handle.height(gripSize).fillMaxWidth())
                Box(Modifier.weight(1f).fillMaxWidth().then(secondVisibility)) { Pane(workspace, node.second) }
            }
        }
        return
    }
    var dropBefore by remember { mutableStateOf<String?>(null) }
    val target = tabDropTarget(workspace, id, null) { if (it) dropBefore = null }
    Column(Modifier.fillMaxSize().onFocusChanged { if (it.hasFocus) workspace.focused = id }.focusGroup()) {
        BoxWithConstraints(Modifier.fillMaxWidth().height(29.dp).background(MaterialTheme.colorScheme.surfaceContainer)) {
            val pinned = node.tabs.filter { it in workspace.pinnedTabs }.map { it to id }
            Row(Modifier.fillMaxSize()) {
                PinnedTabs(workspace, pinned, node.active, maxWidth * .6f, 29.dp)
                Row(Modifier.weight(1f).fillMaxHeight()
                    .dragAndDropTarget(shouldStartDragAndDrop = { TAB_MIME in it.mimeTypes() }, target = target).horizontalScroll(rememberScrollState())) {
                    val palette = MaterialTheme.colorScheme
                    val activeColor = palette.primary
                    node.tabs.filterNot { it in workspace.pinnedTabs }.forEach { tab ->
                        key(tab, palette.onSurface) {
                            val tabTarget = tabDropTarget(workspace, id, tab) { targeted ->
                                if (targeted) dropBefore = tab else if (dropBefore == tab) dropBefore = null
                            }
                            val active = node.active == tab
                            val reveal = remember { BringIntoViewRequester() }
                            LaunchedEffect(active, node.tabs.size, workspace.tabRevealRequest, workspace.label(tab)) { if (active) { withFrameNanos { }; reveal.bringIntoView() } }
                            val tabTextColor = if (active) palette.onSecondaryContainer else palette.onSurface
                            val tabColor by animateColorAsState(
                                if (active) palette.secondaryContainer else palette.surfaceContainer,
                                animationSpec = tween(SIMPLE_EMPHASIS_MS, easing = SimpleMotionEasing), label = "Tab emphasis")
                            Row(Modifier.bringIntoViewRequester(reveal).background(tabColor)
                                .drawWithContent {
                                    drawContent()
                                    if (node.active == tab) drawRect(activeColor, size = Size(size.width, 2.dp.toPx()))
                                    if (dropBefore == tab) drawRect(activeColor, size = Size(2.dp.toPx(), size.height))
                                }
                                .dragAndDropTarget(shouldStartDragAndDrop = { TAB_MIME in it.mimeTypes() }, target = tabTarget)
                                .dragAndDropSource { _ -> DragAndDropTransferData(ClipData(ClipDescription("hickory-tab", arrayOf(TAB_MIME)), ClipData.Item(tab))) }) {
                                val file = workspace.fileTabTarget(tab)
                                if (file == null) {
                                    Text(workspace.label(tab), fontSize = 13.sp, color = tabTextColor,
                                        modifier = Modifier.clickable { workspace.show(tab, id) }.padding(horizontal = 7.dp, vertical = 5.dp))
                                } else {
                                    FileContextLabel(file, workspace, tab, open = { workspace.show(tab, id) }) { click, decoration ->
                                        DecoratedFileName(file.name, decoration, tabTextColor,
                                            click.padding(horizontal = 7.dp, vertical = 5.dp))
                                    }
                                }
                                Text("×", color = tabTextColor, modifier = Modifier.clickable { workspace.close(tab) }.semantics { contentDescription = "Close ${workspace.label(tab)}" }.padding(horizontal = 6.dp, vertical = 5.dp))
                            }
                        }
                    }
                    Spacer(Modifier.width(20.dp).height(29.dp))
            }
            }
        }
        HorizontalDivider()
        Box(Modifier.weight(1f).fillMaxWidth()) {
            PaneContent(workspace, node.active, id)
            PaneEdges(workspace, id)
        }
    }
}

</ui:copy>

## Dock a tab at a pane edge

The four edge drop targets use the same twenty-percent regions as the shared classifier. The central region appends to the existing group without adding a split, and previews the whole pane. Their nodes handle drag events, without pointer gestures that would consume normal editing. The shaded half is a preview rather than a new child in the layout. On drop, validate the internally labeled tab against the current layout before creating or focusing the new group.

<ui:copy id="simple-android-pane-edges">
@Composable private fun PaneEdges(workspace: Workspace, group: String) {
    var selected by remember { mutableStateOf<String?>(null) }
    val color = MaterialTheme.colorScheme.primary
    Box(Modifier.fillMaxSize()) {
        selected?.let { edge ->
            val preview = when (edge) {
                "left" -> Modifier.align(androidx.compose.ui.Alignment.CenterStart).fillMaxWidth(.5f).fillMaxHeight()
                "right" -> Modifier.align(androidx.compose.ui.Alignment.CenterEnd).fillMaxWidth(.5f).fillMaxHeight()
                "top" -> Modifier.align(androidx.compose.ui.Alignment.TopCenter).fillMaxWidth().fillMaxHeight(.5f)
                "bottom" -> Modifier.align(androidx.compose.ui.Alignment.BottomCenter).fillMaxWidth().fillMaxHeight(.5f)
                else -> Modifier.fillMaxSize()
            }
            Box(preview.simpleReveal(SIMPLE_FEEDBACK_MS).background(color.copy(alpha = .18f)).border(2.dp, color))
        }
        listOf("left", "right", "top", "bottom", "center").forEach { edge ->
            val target = remember(workspace, group, edge) { object : DragAndDropTarget {
                override fun onEntered(event: DragAndDropEvent) { selected = edge }
                override fun onExited(event: DragAndDropEvent) { if (selected == edge) selected = null }
                override fun onEnded(event: DragAndDropEvent) { selected = null }
                override fun onDrop(event: DragAndDropEvent): Boolean {
                    selected = null
                    val clip = event.toAndroidDragEvent().clipData ?: return false
                    if (clip.itemCount != 1 || !clip.description.hasMimeType(TAB_MIME) || clip.description.label?.toString() != "hickory-tab") return false
                    val tab = clip.getItemAt(0).text?.toString() ?: return false
                    if (workspace.layout.groups().none { it.id == group } || workspace.layout.groups().none { tab in it.tabs }) return false
                    val id = if (edge == "center") group else java.util.UUID.randomUUID().toString()
                    val next = if (edge == "center") workspace.layout.move(tab, group) else workspace.layout.dock(tab, group, edge, id)
                    return workspace.adoptTabLayout(next, id)
                }
            } }
            val zone = when (edge) {
                "left" -> Modifier.align(androidx.compose.ui.Alignment.CenterStart).fillMaxWidth(.2f).fillMaxHeight()
                "right" -> Modifier.align(androidx.compose.ui.Alignment.CenterEnd).fillMaxWidth(.2f).fillMaxHeight()
                "top" -> Modifier.align(androidx.compose.ui.Alignment.TopCenter).fillMaxWidth(.6f).fillMaxHeight(.2f)
                "bottom" -> Modifier.align(androidx.compose.ui.Alignment.BottomCenter).fillMaxWidth(.6f).fillMaxHeight(.2f)
                else -> Modifier.align(androidx.compose.ui.Alignment.Center).fillMaxWidth(.6f).fillMaxHeight(.6f)
            }
            // These nodes handle platform drags only; normal editor pointer input passes through.
            Box(zone.dragAndDropTarget(shouldStartDragAndDrop = { TAB_MIME in it.mimeTypes() }, target = target))
        }
    }
}

</ui:copy>

## Attach display capabilities to the retained text field

Compute keyword ranges on a background dispatcher and tag them with their source snapshot. OutputTransformation paints only matching results and never changes backing text. Document-word suggestions are an explicit fallback preview; connected language tools use server results. Selection replacement uses TextFieldState.edit, while minimap navigation changes only its retained scroll state. Neither capability grants permission to edit generated files.

A dependency preview scrolls its own list to the provider’s declaration and highlights that line. The surrounding source stays available in the same menu.

The left line-number canvas reads the text field's actual layout and scroll state, so wrapped continuations do not receive a second number. Draw at the measured baseline with the same font size and top padding. A stale layout is ignored until the current text is measured; the editable text remains available. The gutter reserves three digits and grows for larger documents without mounting a second scrolling view.

Native search runs against an immutable source/options request on Dispatchers.Default. The Rust mount supplies its own snapshot and guarded actions to the same floating panel. A changed request cancels publication, while the floating panel leaves the editor mounted and stationary. Each result proposes source edits; DocumentBuffer validates source, permissions, composition and non-overlapping ranges and applies all replacements in one TextFieldState.edit undo transaction. Search navigation unfolds before selecting original UTF-16 offsets. Invalid patterns and more than 10,000 matches refuse replacement instead of using a partial list.

Compose retains source in TextFieldState and applies outermost folds through OutputTransformation; the displayed ellipsis never enters saved bytes. Measured text uses displayed offsets, so convert those offsets back to source for line numbers and debugger menus. Nested folded headers keep their state while a parent hides them. Source-revision equality retires stale positions after programmatic edits. InputTransformation reveals folds on typing and refuses an edit that intersects hidden bytes before it can be committed. A fixed-width left gutter shows − to fold and + to unfold. Map measured display rows back to source headers before placing controls; wrapped continuation rows and hidden headers receive no duplicate icons. Debugger popovers stay on the right.

## Keep search computation separate from Compose state

The scanner returns immutable proposed edits. Literal search owns the starts
before each window boundary and carries any accepted match that crosses it.
The extra lookahead lets either Rust or Java detect a match split across a
window. Java retains its Unicode case rules for the default caseless option.
Regex can contain arbitrary lookarounds and runs against the whole source on
the worker. The panel holds a snapshot until the worker returns and accepts
actions only against the same live editor and revision. UTF-16 offsets match TextFieldState, and capture replacements share the browser vocabulary without relying on Java's replacement-template rules. Invalid expressions or an over-limit result return an error with no edits. The [Kotlin search witnesses](../../../../../test/java/com/hickorydocs/simple/ParityTest.kt.md) check offsets, captures and one-transaction undo through the owning buffer.

<ui:copy id="simple-android-search-model">
data class NativeSourceEdit(val from: Int, val to: Int, val text: String)
data class NativeSearchRequest(val source: String, val query: String, val replacement: String, val caseSensitive: Boolean, val regex: Boolean)
internal const val NativeSearchMatchLimit = 10_000
internal val tooManyNativeMatches = NativeSearchResult(error = "Too many matches. Narrow your search before replacing.")
data class NativeSearchResult(val edits: List<NativeSourceEdit> = emptyList(), val error: String = "")
fun nativeSearchReplacement(template: String, groups: List<String>): String = Regex("\\$([$&]|\\d+)").replace(template) { token ->
    val key = token.groupValues[1]
    when (key) {
        "$" -> "$"
        "&" -> groups.firstOrNull() ?: ""
        else -> (key.length downTo 1).firstNotNullOfOrNull { length ->
            key.take(length).toIntOrNull()?.takeIf { it > 0 && it < groups.size }?.let { groups[it] + key.drop(length) }
        } ?: token.value
    }
}
fun nativeSearch(request: NativeSearchRequest): NativeSearchResult {
    if (request.query.isEmpty()) return NativeSearchResult()
    return try {
        val options = if (request.caseSensitive) setOf(RegexOption.MULTILINE) else setOf(RegexOption.MULTILINE, RegexOption.IGNORE_CASE)
        val expression = Regex(if (request.regex) request.query else Regex.escape(request.query), options)
        val edits = mutableListOf<NativeSourceEdit>()
        for (match in expression.findAll(request.source)) {
            if (match.value.isEmpty()) continue
            if (edits.size >= NativeSearchMatchLimit) return tooManyNativeMatches
            edits.add(NativeSourceEdit(match.range.first, match.range.last + 1, if (request.regex) nativeSearchReplacement(request.replacement, match.groupValues) else request.replacement))
        }
        NativeSearchResult(edits)
    } catch (_: java.util.regex.PatternSyntaxException) { NativeSearchResult(error = "Invalid regular expression. Check the pattern and try again.") }
}
fun validSourceEdits(edits: List<NativeSourceEdit>, length: Int): Boolean {
    var end = 0
    for (edit in edits.sortedBy { it.from }) {
        if (edit.from < end || edit.to < edit.from || edit.to > length) return false
        end = edit.to
    }
    return edits.isNotEmpty()
}
</ui:copy>

## Publish only the current request

The floating panel below computes on a background dispatcher and checks its exact source/options snapshot before enabling navigation or replacement. The editable text field remains mounted throughout.

The editor reads inlay hints for the visible source rows after its layout
matches the current draft. The request is scoped to the current revision,
provider and viewport. The native text layout supplies the row end and
baseline for painting. Labels use trailing space, leaving the text model,
caret and input gestures alone.

The minimap requests named structural symbols from the current source
independently of text layout, scrolling and caret tools. Its existing
scroll control keeps the same bounds and adds marks beside the density
preview and coverage annotations.

Diagnostic underlines use the visible portions of the native text layout's
range path. They keep selection, accessibility and editing on the existing
text field. Hidden source projections stay clear of marks.
The same layout anchors symbol documentation. Mouse motion can request a
visible glyph without moving the caret. The menu, keyboard and accessibility
action use the current caret. Both routes leave the editor in place.

<ui:copy id="simple-android-language-preview">
internal interface MountedFindSnapshot : AutoCloseable {
    suspend fun search(request: NativeSearchRequest): NativeSearchResult
    fun read(): String?
    fun current(): Boolean
    fun selection(): TextRange
    fun select(match: NativeSourceEdit): Boolean
    fun replace(matches: List<NativeSourceEdit>): Boolean
}

internal suspend fun searchLiteralWindows(
    length: Int,
    request: NativeSearchRequest,
    boundary: (Int) -> Int,
    read: (Int, Int) -> String?,
    exact: (Int, Int, ByteArray, Int) -> IntArray?,
): NativeSearchResult {
    val query = request.query
    if (query.isEmpty()) return NativeSearchResult()
    val insensitive = if (request.caseSensitive) null else java.util.regex.Pattern.compile(
        query, java.util.regex.Pattern.LITERAL or java.util.regex.Pattern.CASE_INSENSITIVE or
            java.util.regex.Pattern.UNICODE_CASE,
    )
    val needle = if (insensitive == null) query.toByteArray(Charsets.UTF_8) else ByteArray(0)
    val edits = mutableListOf<NativeSourceEdit>()
    var start = 0
    while (start < length) {
        kotlinx.coroutines.currentCoroutineContext().ensureActive()
        val cut = boundary((start.toLong() + 65_536).coerceAtMost(length.toLong()).toInt())
        val end = boundary((cut.toLong() + query.length * 2L).coerceAtMost(length.toLong()).toInt())
        val remaining = NativeSearchMatchLimit - edits.size
        val matches = if (insensitive == null) {
            exact(start, end, needle, remaining + 1)
        } else {
            read(start, end)?.let { window ->
                val matcher = insensitive.matcher(window)
                val pairs = ArrayList<Int>()
                while (pairs.size / 2 <= remaining && matcher.find() && start + matcher.start() < cut) {
                    pairs.add(start + matcher.start())
                    pairs.add(start + matcher.end())
                }
                pairs.toIntArray()
            }
        } ?: return NativeSearchResult(error = "Could not read the current source.")
        for (index in matches.indices step 2) {
            if (matches[index] >= cut) break
            if (edits.size >= NativeSearchMatchLimit) return tooManyNativeMatches
            edits.add(NativeSourceEdit(matches[index], matches[index + 1], request.replacement))
        }
        start = maxOf(cut, edits.lastOrNull()?.to ?: 0)
    }
    return NativeSearchResult(edits)
}

@Composable internal fun NativeFindPanel(
    buffer: DocumentBuffer,
    modifier: Modifier = Modifier,
    mountedRevision: Long = 0,
    capture: (() -> MountedFindSnapshot?)? = null,
) {
    val request = NativeSearchRequest(if (capture == null) buffer.text else "", buffer.findQuery,
        buffer.findReplacement, buffer.findCase, buffer.findRegex)
    val run = remember(buffer, buffer.file.path, request, mountedRevision, capture) { Any() }
    var measured by remember { mutableStateOf<Any?>(null) }
    var result by remember { mutableStateOf(NativeSearchResult()) }
    var snapshot by remember { mutableStateOf<MountedFindSnapshot?>(null) }
    var notice by remember { mutableStateOf("") }
    val scope = rememberCoroutineScope()
    val focus = remember { FocusRequester() }
    LaunchedEffect(Unit) { focus.requestFocus() }
    LaunchedEffect(run) {
        notice = ""
        kotlinx.coroutines.delay(100)
        val source = capture?.invoke()
        try {
            val found = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
                if (source != null) source.search(request)
                else if (capture == null) nativeSearch(request)
                else NativeSearchResult(error = "Search is waiting for the editor to synchronize.")
            }
            snapshot = source
            result = found
            measured = run
            kotlinx.coroutines.awaitCancellation()
        } finally {
            if (measured === run) {
                snapshot = null
                measured = null
            }
            source?.close()
        }
    }
    val current = measured === run && result.error.isEmpty()
    fun selection() = snapshot?.selection() ?: buffer.state.selection
    fun move(backwards: Boolean = false) {
        if (!current || result.edits.isEmpty()) return
        val selection = selection()
        val match = if (backwards) result.edits.lastOrNull { it.to <= selection.min } ?: result.edits.last()
            else result.edits.firstOrNull { it.from >= selection.max } ?: result.edits.first()
        val selected = snapshot?.select(match) ?: buffer.selectSourceRange(match.from, match.to, request.source)
        if (!selected) notice = "Text changed or input is composing. Finish typing and search again."
    }
    fun replace(all: Boolean) {
        if (!current || buffer.readOnly) return
        val selection = selection()
        val edits = if (all) result.edits else result.edits.filter { it.from == selection.min && it.to == selection.max }
        if (edits.isEmpty()) { move(); return }
        if (!(snapshot?.replace(edits) ?: buffer.applySourceEdits(edits, request.source))) {
            notice = "Replacement refused. Finish typing and search the current text again."
        }
    }
    fun selectAll() {
        val edits = result.edits
        if (!current || edits.size !in 2..256) return
        val original = snapshot
        if (original == null) {
            if (buffer.selectMultiple(edits, request.source)) buffer.closeFind()
            return
        }
        if (!original.current()) return
        val copy = capture?.invoke() ?: return
        scope.launch(start = kotlinx.coroutines.CoroutineStart.UNDISPATCHED) {
            val text = copy.use { kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { it.read() } }
            if (text != null && measured === run && original.current() && buffer.selectMultiple(edits, text)) buffer.closeFind()
            else if (measured === run) notice = "Text changed. Search the current text again."
        }
    }
    Surface(modifier.widthIn(max = 360.dp).heightIn(max = 360.dp), tonalElevation = 4.dp, shadowElevation = 4.dp) {
        Column(Modifier.verticalScroll(rememberScrollState()).padding(8.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("Find and replace", modifier = Modifier.weight(1f), fontSize = 12.sp)
                TextButton(onClick = { buffer.closeFind() }) { Text("Close search") }
            }
            OutlinedTextField(buffer.findQuery, { buffer.findQuery = it }, label = { Text("Find") }, singleLine = true, modifier = Modifier.fillMaxWidth().focusRequester(focus))
            WithDisabledReason(if (buffer.readOnly) "This source is read-only." else null) { available -> OutlinedTextField(buffer.findReplacement, { buffer.findReplacement = it }, label = { Text("Replace with") }, singleLine = true, enabled = available, modifier = Modifier.fillMaxWidth()) }
            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(buffer.findCase, { buffer.findCase = it }); Text("Match case", fontSize = 12.sp)
                Checkbox(buffer.findRegex, { buffer.findRegex = it }); Text("Regex", fontSize = 12.sp)
            }
            Row {
                WithDisabledReason(if (!(current)) "Refresh the results against the current source." else if (!(result.edits.isNotEmpty())) "There are no matching replacements." else null) { available -> TextButton(enabled = available, onClick = { move(true) }) { Text("Previous") } }
                WithDisabledReason(if (!(current)) "Refresh the results against the current source." else if (!(result.edits.isNotEmpty())) "There are no matching replacements." else null) { available -> TextButton(enabled = available, onClick = { move() }) { Text("Next") } }
            }
            Row {
                WithDisabledReason(if (!(current)) "Refresh the results against the current source." else if (!(result.edits.isNotEmpty())) "There are no matching replacements." else if (buffer.readOnly) "This source is read-only." else null) { available -> TextButton(enabled = available, onClick = { replace(false) }) { Text("Replace") } }
                WithDisabledReason(if (!(current)) "Refresh the results against the current source." else if (!(result.edits.isNotEmpty())) "There are no matching replacements." else if (buffer.readOnly) "This source is read-only." else null) { available -> TextButton(enabled = available, onClick = { replace(true) }) { Text("Replace all") } }
            }
            WithDisabledReason(if (!(current)) "Refresh the results against the current source." else if (result.edits.size !in 2..256) "Select between 2 and 256 current matches." else null) { available -> TextButton(enabled = available, onClick = { selectAll() }) { Text("Select all matches") } }
            Text(if (notice.isNotEmpty()) notice else if (measured !== run) "Searching…" else if (result.error.isNotEmpty()) result.error else "${result.edits.size} matches", fontSize = 12.sp, modifier = Modifier.semantics { contentDescription = "Search status" })
            if (buffer.readOnly) Text("Read-only · searching is available", fontSize = 12.sp)
        }
    }
}

data class SimpleFold(val line: Int, val from: Int, val to: Int)
private val simpleWholeWord = Regex("[\\p{L}\\p{N}_][\\p{L}\\p{M}\\p{N}_\\u200C\\u200D]*")
private val simpleWordPieces = Regex("(?:\\p{Lu}\\p{M}*)+(?=\\p{Lu}\\p{M}*\\p{Ll})|(?:\\p{Lu}\\p{M}*)?(?:\\p{Ll}\\p{M}*)+|(?:\\p{Lu}\\p{M}*)+|(?:\\p{N}\\p{M}*)+|\\p{L}[\\p{L}\\p{M}\\u200C\\u200D]*")
fun simpleWordOffset(source: String, offset: Int, forward: Boolean, pieces: Boolean): Int {
    val probe = if (!forward && offset > 0) offset - 1 else offset
    val start = if (probe == 0) 0 else source.lastIndexOf('\n', probe - 1) + 1
    val end = source.indexOf('\n', probe).let { if (it < 0) source.length else it + 1 }
    val matches = (if (pieces) simpleWordPieces else simpleWholeWord).findAll(source.substring(start, end))
    return if (forward) matches.map { start + it.range.last + 1 }.firstOrNull { it > offset } ?: end
    else matches.map { start + it.range.first }.lastOrNull { it < offset } ?: start
}

fun simpleIndent(source: String): String {
    val prefixes = source.take(16_384).lineSequence().take(200).filter { it.isNotBlank() }.map { it.takeWhile { c -> c == ' ' || c == '\t' } }.toList()
    if (prefixes.count { it.startsWith("\t") } > prefixes.count { it.startsWith(" ") }) return "\t"
    fun gcd(a: Int, b: Int): Int = if (b == 0) a else gcd(b, a % b)
    val width = prefixes.filter { it.isNotEmpty() && it.all { c -> c == ' ' } }.fold(0) { width, prefix -> gcd(width, prefix.length) }
    return " ".repeat(if (width in 1..8) width else 4)
}
fun simpleNewlineText(source: String, offset: Int): String {
    val start = if (offset == 0) 0 else source.lastIndexOf('\n', offset - 1) + 1
    val end = source.indexOf('\n', offset)
    val crlf = if (end >= 0) end > 0 && source[end - 1] == '\r' else start >= 2 && source[start - 2] == '\r'
    return (if (crlf) "\r\n" else "\n") + source.substring(start, offset).takeWhile { it == ' ' || it == '\t' }
}
fun simpleBackspaceStart(source: String, offset: Int): Int? {
    val start = if (offset == 0) 0 else source.lastIndexOf('\n', offset - 1) + 1
    val before = source.substring(start, offset)
    if (before.isEmpty() || before.any { it != ' ' }) return null
    val unit = simpleIndent(source)
    if (unit == "\t") return null
    return offset - ((before.length - 1) % unit.length + 1)
}
fun simpleTabText(source: String, offset: Int): String {
    val unit = simpleIndent(source)
    if (unit == "\t") return unit
    val column = offset - (if (offset == 0) 0 else source.lastIndexOf('\n', offset - 1) + 1)
    return " ".repeat(unit.length - column % unit.length)
}
fun simpleTabEdits(source: String, from: Int, to: Int, outdent: Boolean = false): List<NativeSourceEdit> {
    if (from == to && !outdent) return listOf(NativeSourceEdit(from, to, simpleTabText(source, from)))
    val unit = simpleIndent(source)
    var offset = if (from == 0) 0 else source.lastIndexOf('\n', from - 1) + 1
    val edits = mutableListOf<NativeSourceEdit>()
    do {
        if (outdent) {
            val tail = source.substring(offset)
            val count = if (tail.startsWith("\t")) 1 else minOf(if (unit == "\t") 4 else unit.length, tail.takeWhile { it == ' ' }.length)
            if (count > 0) edits.add(NativeSourceEdit(offset, offset + count, ""))
        } else edits.add(NativeSourceEdit(offset, offset, unit))
        val next = source.indexOf('\n', offset)
        if (next < 0) break
        offset = next + 1
    } while (offset < to)
    return edits
}
fun simpleFoldRanges(source: String, markdown: Boolean = false): List<SimpleFold> {
    data class Header(val line: Int, val indent: Int, val end: Int)
    val rows = source.split('\n'); val stack = mutableListOf<Header>(); val result = mutableListOf<SimpleFold>()
    var offset = 0; var last = -1
    for (line in 0..rows.size) {
        val row = rows.getOrNull(line)
        if (row != null && row.isBlank()) { offset += row.length + 1; continue }
        val indent = row?.takeWhile { it == ' ' || it == '\t' }?.sumOf { if (it == '\t') 4 else 1 } ?: -1
        while (stack.isNotEmpty() && stack.last().indent >= indent) {
            val header = stack.removeAt(stack.lastIndex)
            if (last > header.end) result.add(SimpleFold(header.line, header.end, last))
        }
        if (row != null) { last = offset + row.length; stack.add(Header(line, indent, last)); offset = last + 1 }
    }
    if (markdown) {
        data class Section(val line: Int, val level: Int, val end: Int)
        val headings = mutableListOf<Section>(); val sections = mutableListOf<Section>(); val starts = mutableListOf<Int>()
        var position = 0; var fence = ""; var payload = ""; var previous: Section? = null
        var patch = -1
        val patchRows = mutableSetOf<Int>()
        val patchFolds = mutableListOf<SimpleFold>()
        fun finishPatch(end: Int) {
            if (patch < 0) return
            patchRows.addAll(patch until end)
            fun endOf(line: Int) = starts[line] + rows[line].removeSuffix("\r").length
            for (hunk in simplePatchHunks(rows, patch + 1, end)) {
                patchFolds.add(SimpleFold(hunk.header, endOf(hunk.header), endOf(hunk.end)))
            }
            patch = -1
        }
        for ((line, row) in rows.withIndex()) {
            starts.add(position); val end = position + row.length; position = end + 1
            val trimmed = row.trim()
            if (payload.isNotEmpty()) {
                if (trimmed.contains(":" + payload + ">") && trimmed.contains("</")) { finishPatch(line); payload = "" }
                previous = null; continue
            }
            if (fence.isNotEmpty()) {
                if (trimmed.length >= fence.length && trimmed.all { it == fence[0] }) { finishPatch(line); fence = "" }
                previous = null; continue
            }
            val marker = Regex("""^ {0,3}(`{3,}|~{3,})""").find(row)
            if (marker != null) {
                fence = marker.groupValues[1]
                if (row.substring(marker.range.last + 1).trim().split(Regex("\\s+"), limit = 2).first() in listOf("diff", "patch")) patch = line
                previous = null; continue
            }
            val literal = Regex("""^ {0,3}<[\w.-]+:(file|copy|cut|exec|patch|entry|diagram|math|table)\b[^>]*>""").find(row)
            if (literal != null) {
                if (!trimmed.contains("</") && !trimmed.endsWith("/>")) {
                    payload = literal.groupValues[1]; if (payload == "patch") patch = line
                }
                previous = null; continue
            }
            val heading = Regex("""^ {0,3}(#{1,6})(?:[ \t]+|$)""").find(row)
            if (heading != null) { headings.add(Section(line, heading.groupValues[1].length, end)); previous = null }
            else if (previous != null && Regex("""^ {0,3}(?:=+|-+)\s*$""").matches(row)) { headings.add(previous.copy(level = if (trimmed[0] == '=') 1 else 2)); previous = null }
            else previous = if (trimmed.isNotEmpty() && !row.startsWith("    ") && !row.startsWith('\t')) Section(line, 0, end) else null
        }
        finishPatch(rows.size)
        result.removeAll { it.line in patchRows }; result.addAll(patchFolds)
        for (heading in headings + Section(rows.size, 0, source.length)) {
            while (sections.isNotEmpty() && sections.last().level >= heading.level) {
                val top = sections.removeAt(sections.lastIndex)
                val end = if (heading.line < rows.size) starts[heading.line] - 1 else source.length
                if (end > top.end) { result.removeAll { it.line == top.line }; result.add(SimpleFold(top.line, top.end, end)) }
            }
            sections.add(heading)
        }
    }
    return result.sortedBy { it.from }
}
// Only outermost folds change displayed offsets; nested state survives unfolding its parent.
fun outerFolds(ranges: List<SimpleFold>): List<SimpleFold> {
    var end = -1
    return ranges.sortedBy { it.from }.filter { if (it.from >= end) { end = it.to; true } else false }
}
fun foldDisplay(source: String, ranges: List<SimpleFold>): String {
    if (ranges.isEmpty()) return source
    val result = StringBuilder(source)
    outerFolds(ranges).asReversed().forEach { result.replace(it.from, it.to, " …") }
    return result.toString()
}
fun foldSourceOffset(displayOffset: Int, ranges: List<SimpleFold>): Int {
    var removed = 0
    for (range in outerFolds(ranges)) {
        val start = range.from - removed
        if (displayOffset <= start) break
        if (displayOffset < start + 2) return range.from
        removed += range.to - range.from - 2
    }
    return displayOffset + removed
}

</ui:copy>

Keep a preferred x across vertical moves, including empty and shorter cells. User edits, caret motion and non-consuming pointer observation retire that goal. Navigation assigns selection directly, so its programmatic focus/selection is not mistaken for user input.

Arrow keys carry the current layout’s caret x into the target field and set a
collapsed TextFieldValue selection after that target has layout. Interior left/right arrows and selected-text/modifier gestures remain native editing operations; only a collapsed caret at the matching boundary exits. Left enters at
the end and right at the start. Request serials prevent later typing/layout
passes from reapplying an obsolete caret. Scroll an unmounted destination into
view before its own effect requests focus.

Arrow keys commit the current cell through the snapshot guard, then request
focus by row/column. Cell identity must not depend on its source offset because
editing an earlier cell moves later offsets. A bordered source button reveals
only this table; the return button restores grids without replacing the field.
CSV uses its delimiter-aware serializer so quoting survives an edit.

## Give a table one spreadsheet-shaped place in the editor

The bundled spreadsheet uses the WebView's two inner edges for focused
controls. The native grids can still paint a continuous number band when the
bundle is unavailable or the document editor opens its compact table preview.

The output transformation replaces only displayed bytes with a bounded set of placeholder rows. The original TextFieldState remains the save and undo authority. One ordered replacement list drives both directions of offset mapping, line numbers, folds, debugger icons and widget placement; placeholder continuations never acquire extra line actions. The [projection witness](../../../../../test/java/com/hickorydocs/simple/ParityTest.kt.md) checks Unicode, CRLF, literal code and the following prose's source position.

The grid scrolls inside its reserved viewport, labels rows and columns, and applies a cell on Return/Done or focus loss. A stale snapshot or read-only owner cannot authorize a write. Source reveal removes the presentation transformation; it does not recreate the field or its undo stack.

The local shared spreadsheet sends typed messages through a narrow Android bridge. Source changes must name the current revision, match the entire current text, and pass DocumentBuffer’s permission/composition guard. Compose’s existing text-state edit retains undo. Only three fixed formula routes are forwarded. Network loads and nonlocal navigation are disabled. Readable native cells remain until the local bundle announces readiness. Height changes update the placeholder projection at the current font scale, keeping subsequent prose below the same grid rectangle.

<ui:copy id="simple-android-table-grid">
// A terminal screen has no stdin path. Expectations and captured bytes use
// the same renderer; editing an expectation goes back to its guarded source.
@Composable private fun NativeInlineTerminal(text: String, modifier: Modifier = Modifier, editSource: (() -> Unit)? = null) {
    val palette = MaterialTheme.colorScheme
    val output = text.contains("\u001eHICKORY_DISPLAY ")
    Column(modifier.background(palette.surface, androidx.compose.foundation.shape.RoundedCornerShape(6.dp)).border(1.dp, palette.outlineVariant, androidx.compose.foundation.shape.RoundedCornerShape(6.dp)).clip(androidx.compose.foundation.shape.RoundedCornerShape(6.dp)).semantics { contentDescription = "Output terminal" }) {
        Row(Modifier.fillMaxWidth().background(palette.surfaceContainer).padding(horizontal = 8.dp, vertical = 4.dp), verticalAlignment = androidx.compose.ui.Alignment.CenterVertically) {
            Text(if (output) "Output" else "›_  Terminal", color = palette.onSurface, fontFamily = FontFamily.Monospace, fontSize = 11.sp)
            Spacer(Modifier.weight(1f))
            if (editSource != null) Text("Edit source text", color = palette.onSurface, fontSize = 11.sp, modifier = Modifier.clickable(onClick = editSource))
        }
        NativeMathView(text, Modifier.fillMaxWidth().weight(1f), diagramRenderer = if (output) "notebook" else "terminal")
    }
}

// One projection drives the text field, line numbers, debugger rail and grid anchors.
// Its offsets always map back to the retained source, including Unicode and folds.
data class EditorReplacement(val from: Int, val to: Int, val text: String)
fun editorReplacements(folds: List<SimpleFold>, tables: List<InlineTable>, source: String = "", diagrams: List<InlineDiagram> = emptyList(), equations: List<InlineEquation> = emptyList(), outputs: Map<Int, String> = emptyMap(), fontScale: Float = 1f,
    renderedEquations: List<InlineEquation> = emptyList(),
    markdown: List<MarkdownMarker> = emptyList(),
    proseBreaks: List<Int> = emptyList(),
): List<EditorReplacement> {
    val tabs = mutableListOf<EditorReplacement>()
    var column = 0
    source.forEachIndexed { offset, char ->
        if (char == '\t') { val width = 4 - column % 4; tabs.add(EditorReplacement(offset, offset + 1, " ".repeat(width))); column += width }
        else if (char == '\n') column = 0 else column++
    }
    // Reserve read-only preview whitespace after the source paragraph. The
    // projection maps every preview offset back to its unchanged source anchor.
    val math = equations.groupBy { it.line }.values.map { values ->
        val end = source.indexOf('\n', values.maxOf { it.renderedTo }).let { if (it < 0) source.length else it }
        EditorReplacement(end, end, "\n ".repeat(kotlin.math.ceil(88f / (13f * fontScale.coerceAtLeast(.1f))).toInt() + 1))
    }
    // Derive preview rows from the editor's 13sp font and current font scale.
    // A reduced font must still reserve the fixed preview's height in dp.
    val outputSpace = outputs.keys.mapNotNull { line -> debugLineOffset(source, line)?.let { start ->
        val end = source.indexOf('\n', start).let { if (it < 0) source.length else it }
        EditorReplacement(end, end, "\n ".repeat(kotlin.math.ceil(188f / (13f * fontScale.coerceAtLeast(.1f))).toInt() + 1))
    } }
    val equationText = renderedEquations.map { EditorReplacement(it.renderedFrom, it.renderedTo, " ") }
    val prose = proseBreaks.map { EditorReplacement(it - if (source.getOrNull(it - 1) == '\r') 1 else 0, it + 1, " ") }
    val candidates = outputSpace + math + equationText + prose + diagrams.map { EditorReplacement(it.from, it.to, " \n".repeat(8) + " ") } + markdown.map { EditorReplacement(it.from, it.to, it.label) } + tabs + folds.map { EditorReplacement(it.from, it.to, " …") } + tables.map { EditorReplacement(it.from, it.to, " \n".repeat(it.displayRows - 1) + " ") }
    val result = mutableListOf<EditorReplacement>()
    for (item in candidates.sortedWith(compareBy<EditorReplacement> { it.from }.thenByDescending { it.to })) {
        if (result.lastOrNull()?.to?.let { it > item.from } != true) result.add(item)
    }
    return result
}
fun editorDisplay(source: String, replacements: List<EditorReplacement>): String {
    val result = StringBuilder(source)
    replacements.asReversed().forEach { result.replace(it.from, it.to, it.text) }
    return result.toString()
}
fun editorSourceOffset(offset: Int, replacements: List<EditorReplacement>): Int {
    var removed = 0
    for (item in replacements) {
        val start = item.from - removed
        if (offset <= start) break
        if (offset < start + item.text.length) return item.from
        removed += item.to - item.from - item.text.length
    }
    return offset + removed
}
fun editorDisplayOffset(offset: Int, replacements: List<EditorReplacement>): Int {
    var removed = 0
    for (item in replacements) {
        if (offset <= item.from) break
        if (offset < item.to) return item.from - removed
        removed += item.to - item.from - item.text.length
    }
    return offset - removed
}
fun tableColumnName(index: Int): String {
    var value = index + 1; var name = ""
    while (value > 0) { value--; name = ('A' + value % 26) + name; value /= 26 }
    return name
}
// Native layout supplies the hit-test offset; policy always returns a collapsed,
// bounded selection so focus cannot turn navigation into select-all replacement.
fun gridHorizontalExit(selection: TextRange, length: Int, direction: Int): Boolean =
    selection.collapsed && selection.start in 0..length &&
        (if (direction < 0) selection.start == 0 else direction > 0 && selection.end == length)
fun gridCaretSelection(text: String, x: Float, edge: Int, offsetAtX: (Float) -> Int): TextRange {
    val offset = if (edge < 0) text.length else if (edge > 0) 0 else offsetAtX(x)
    return TextRange(offset.coerceIn(0, text.length))
}
class GridVerticalCaretGoal {
    private var x: Float? = null
    fun position(measured: Float): Float = (x ?: measured).also { x = it }
    fun reset() { x = null }
}
private data class GridCaretRequest(val row: Int, val column: Int, val x: Float, val edge: Int, val serial: Int)
@Composable internal fun TableRowLabel(label: String) {
    Box(
        Modifier.width(32.dp).height(28.dp)
            .background(MaterialTheme.colorScheme.primary.copy(alpha = .12f)).padding(end = 5.dp),
        contentAlignment = Alignment.CenterEnd,
    ) {
        Text(label, fontFamily = FontFamily.Monospace, fontSize = 12.sp)
    }
}

@Composable private fun NativeFallbackTableGrid(table: InlineTable, source: String, buffer: DocumentBuffer, modifier: Modifier = Modifier, onEditing: (Boolean) -> Unit = {}) {
    var navigation by remember { mutableStateOf<GridCaretRequest?>(null) }
    var navigationSerial by remember { mutableStateOf(0) }
    val verticalGoal = remember { GridVerticalCaretGoal() }
    var caretTarget by remember { mutableStateOf<Pair<Int, Int>?>(null) }
    val list = rememberLazyListState()
    val scope = rememberCoroutineScope()
    val focus = remember(table.rows.map { it.size }) { table.rows.map { row -> row.map { FocusRequester() } } }
    Column(modifier.background(LocalIDEEditorPalette.current.background).border(1.dp, MaterialTheme.colorScheme.outlineVariant).semantics { contentDescription = "Inline table grid" }) {
        Row(Modifier.fillMaxWidth().height(28.dp), verticalAlignment = Alignment.CenterVertically) {
            Text("Table", fontSize = 12.sp, modifier = Modifier.weight(1f).padding(start = 6.dp))
            OutlinedButton(onClick = { if (buffer.text == source && buffer.inlineMarkup.source == source) buffer.sourceTable = table.from }) { Text("Edit source text", fontSize = 12.sp) }
        }
        Box(Modifier.weight(1f).horizontalScroll(rememberScrollState())) {
          LazyColumn(Modifier.width((32 + 140 * table.rows.maxOf { it.size }).dp).fillMaxHeight(), state = list) {
            item { Row {
                TableRowLabel("#")
                repeat(table.rows.maxOf { it.size }) { column -> Text(tableColumnName(column), fontSize = 12.sp, modifier = Modifier.width(140.dp).height(28.dp).border(0.5.dp, MaterialTheme.colorScheme.outlineVariant).padding(4.dp)) }
            } }
            itemsIndexed(table.rows) { row, cells ->
                Row {
                    TableRowLabel("${row + 1}")
                    cells.forEach { cell -> key(cell.column) {
                        var draft by remember { mutableStateOf(TextFieldValue(cell.value)) }
                        var layout by remember { mutableStateOf<TextLayoutResult?>(null) }
                        var applied by remember { mutableStateOf<Int?>(null) }
                        LaunchedEffect(cell.value) { if (draft.text != cell.value) draft = TextFieldValue(cell.value, TextRange(draft.selection.end.coerceAtMost(cell.value.length))) }
                        LaunchedEffect(navigation, layout) {
                            val request = navigation
                            val measured = layout
                            if (request != null && request.row == row && request.column == cell.column && applied != request.serial && measured != null && measured.layoutInput.text.text == draft.text) {
                                val caret = gridCaretSelection(draft.text, request.x, request.edge) { measured.getOffsetForPosition(Offset(it, 0f)) }
                                draft = draft.copy(selection = caret); applied = request.serial
                                focus[row][cell.column].requestFocus()
                                if (navigation?.serial == request.serial) navigation = null
                            }
                        }
                        var notice by remember { mutableStateOf("") }
                        var focused by remember { mutableStateOf(false) }
                        val commit = { if (draft.text != cell.value && (buffer.inlineMarkup.source != source || !buffer.applySourceEdits(listOf(NativeSourceEdit(cell.from, cell.to, inlineCellText(draft.text, cell.format, cell.delimiter))), source))) notice = "Table changed. Reopen the cell and try again." }
                        val latestCommit by rememberUpdatedState(commit)
                        DisposableEffect(Unit) { onDispose { latestCommit() } }
                        BasicTextField(value = draft, onValueChange = { if (it.text != draft.text || it.selection != draft.selection) verticalGoal.reset(); draft = it }, readOnly = buffer.readOnly, singleLine = true, onTextLayout = { layout = it },
                            keyboardActions = androidx.compose.foundation.text.KeyboardActions(onDone = { commit() }), keyboardOptions = KeyboardOptions(imeAction = androidx.compose.ui.text.input.ImeAction.Done),
                            textStyle = TextStyle(fontSize = 13.sp, fontWeight = if (row == 0) FontWeight.SemiBold else FontWeight.Normal, color = MaterialTheme.colorScheme.onSurface),
                            modifier = Modifier.width(140.dp).height(28.dp).border(0.5.dp, MaterialTheme.colorScheme.outlineVariant).padding(4.dp)
                                .focusRequester(focus[row][cell.column])
                                .pointerInput(buffer) { awaitEachGesture { awaitFirstDown(requireUnconsumed = false); verticalGoal.reset(); waitForUpOrCancellation() } }
                                .onPreviewKeyEvent { event ->
                                    if (event.type == KeyEventType.KeyDown && (event.key in listOf(Key.DirectionLeft, Key.DirectionRight, Key.MoveHome, Key.MoveEnd) || (event.key in listOf(Key.DirectionUp, Key.DirectionDown) && (event.isShiftPressed || event.isCtrlPressed || event.isAltPressed || event.isMetaPressed)))) verticalGoal.reset()
                                    if (event.type != KeyEventType.KeyDown || draft.composition != null || event.isShiftPressed || event.isCtrlPressed || event.isAltPressed || event.isMetaPressed) false else {
                                        val delta = when (event.key) { Key.DirectionUp -> -1 to 0; Key.DirectionDown -> 1 to 0; Key.DirectionLeft -> 0 to -1; Key.DirectionRight -> 0 to 1; else -> null }
                                        if (delta == null || delta.second != 0 && !gridHorizontalExit(draft.selection, draft.text.length, delta.second)) false else {
                                            val measured = layout
                                            val actualX = measured?.getCursorRect(draft.selection.end.coerceAtMost(measured.layoutInput.text.length))?.left ?: 0f
                                            val x = if (delta.second == 0) verticalGoal.position(actualX) else actualX
                                            commit()
                                            val nextRow = (row + delta.first).coerceIn(table.rows.indices)
                                            val nextColumn = (cell.column + delta.second).coerceIn(table.rows[nextRow].indices)
                                            if (nextRow != row || nextColumn != cell.column) {
                                                navigationSerial += 1
                                                val request = GridCaretRequest(nextRow, nextColumn, x, delta.second, navigationSerial)
                                                caretTarget = nextRow to nextColumn
                                                navigation = request
                                                if (list.layoutInfo.visibleItemsInfo.none { it.index == nextRow + 1 }) scope.launch { if (navigation?.serial == request.serial) list.scrollToItem(nextRow + 1) }
                                            }
                                            true
                                        }
                                    }
                                }
                                .onFocusChanged { state ->
                                    val wasFocused = focused; focused = state.isFocused; onEditing(focused)
                                    if (focused && caretTarget != (row to cell.column)) { verticalGoal.reset(); caretTarget = row to cell.column }
                                    if (focused && navigation?.let { it.row != row || it.column != cell.column } == true) navigation = null
                                    if (wasFocused && !focused) commit()
                                }
                                .semantics { contentDescription = "Row ${row + 1}, column ${tableColumnName(cell.column)}"; if (notice.isNotEmpty()) error(notice) })
                    } }
                }
            }
          }
        }
    }
}

// The local page owns spreadsheet gestures; this controller owns source authority.
private class NativeTableController(val buffer: DocumentBuffer, val scope: kotlinx.coroutines.CoroutineScope, val onReady: () -> Unit, val onUnavailable: () -> Unit) {
    var table: InlineTable? = null
    var source = ""
    var revision = java.util.UUID.randomUUID().toString()
    var readOnly = true
    private var acceptedSource: String? = null
    private var acceptedTable: InlineTable? = null
    var ready = false
    var view: android.webkit.WebView? = null
    fun update(value: InlineTable, text: String) {
        val current = if (acceptedSource == text) acceptedTable ?: value else value
        val unavailable = buffer.readOnly || (buffer.inlineMarkup.source != text && acceptedSource != text)
        if (source != text || table?.from != current.from || table?.to != current.to || readOnly != unavailable) revision = java.util.UUID.randomUUID().toString()
        table = current; source = text; readOnly = unavailable
        display()
    }
    fun display() {
        val table = table ?: return
        if (!ready || table.to > source.length) return
        val snapshot = org.json.JSONObject().put("revision", revision).put("source", source.substring(table.from, table.to))
            .put("format", table.rows.firstOrNull()?.firstOrNull()?.format ?: "csv").put("delimiter", table.rows.firstOrNull()?.firstOrNull()?.delimiter ?: ",")
            .put("calculationRevision", buffer.receipts.toString()).put("readonly", readOnly).put("language", inlineTableAttribute("language", table, source))
            .put("header", inlineTableAttribute("header", table, source) != "false")
        if (buffer.followWorkspaceLink != null) snapshot.put("documentPath", buffer.file.path)
        inlineTableAttribute("id", table, source)?.let { id -> snapshot.put("scope", org.json.JSONObject().put("source", source).put("table", id).put("document", buffer.file.docID)) }
        view?.evaluateJavascript("globalThis.hickoryTable?.update($snapshot)", null)
    }
    @android.webkit.JavascriptInterface fun postMessage(json: String) {
        if (json.length > 1_100_000) return
        view?.post { runCatching { receive(org.json.JSONObject(json)) } }
    }
    private fun receive(event: org.json.JSONObject) {
        if (view == null) return
        when (event.optString("kind")) {
            "ready" -> { ready = true; display(); onReady() }
            "unavailable" -> { ready = false; onUnavailable() }
            "formula" -> {
                val operation = event.optString("operation")
                if (operation !in listOf("languages", "evaluate", "trace") || !event.has("id")) return
                val id = event.getInt("id")
                scope.launch {
                    try {
                        val engine = buffer.receiptEngine ?: error("Reconnect to the workspace to evaluate formulas. Table source is still editable.")
                        val body = if (operation == "languages") null else org.json.JSONObject().put("language", event.optString("language")).put("rows", event.optJSONArray("rows") ?: org.json.JSONArray())
                        event.optJSONObject("scope")?.let { body?.put("scope", it) }
                        val result = engine.request(if (operation == "languages") "GET" else "POST", "/api/formula/$operation", body)
                        reply(id, result, null)
                    } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
                    catch (error: Exception) { reply(id, org.json.JSONObject.NULL, error.message ?: "Formula request failed. Check the workspace connection and retry.") }
                }
            }
            "link" -> if (event.optString("revision") == revision && buffer.text == source &&
                table?.rows?.firstOrNull()?.firstOrNull()?.format == "markdown") {
                buffer.followWorkspaceLink?.invoke(event.optString("href"))
            }
            "height" -> if (event.optString("revision") == revision && buffer.text == source) {
                val height = event.optDouble("height")
                if (height.isFinite()) table?.let { buffer.tableHeights[it.from] = kotlin.math.ceil(height).toInt().coerceIn(30, 1200) }
            }
            "change" -> {
                val table = table ?: return
                if (event.optString("revision") != revision || buffer.text != source || buffer.readOnly || (buffer.inlineMarkup.source != source && acceptedSource != source) || !event.has("source")) { display(); return }
                val text = event.getString("source")
                if (text.length > 1_000_000) return
                acceptedSource = source.replaceRange(table.from, table.to, text); acceptedTable = table.copy(to = table.from + text.length)
                if (buffer.applySourceEdits(listOf(NativeSourceEdit(table.from, table.to, text)), source)) update(acceptedTable!!, buffer.text)
                else { acceptedSource = null; acceptedTable = null; display() }
            }
        }
    }
    private fun reply(id: Int, value: Any, error: String?) {
        val args = org.json.JSONArray().put(id).put(value).put(error ?: org.json.JSONObject.NULL)
        view?.evaluateJavascript("globalThis.hickoryTable?.reply(...$args)", null)
    }
}
@android.annotation.SuppressLint("SetJavaScriptEnabled")
@Composable private fun InlineTableGrid(table: InlineTable, source: String, buffer: DocumentBuffer, modifier: Modifier = Modifier) {
    var ready by remember { mutableStateOf(false) }
    var legacyFocused by remember { mutableStateOf(false) }
    val showShared = ready && !legacyFocused
    val appearance = previewAppearanceScript(LocalWorkspaceDark.current, LocalIDEEditorPalette.current.background.toArgb())
    val scope = rememberCoroutineScope()
    val controller = remember(buffer) { NativeTableController(buffer, scope, onReady = { ready = true }, onUnavailable = { ready = false }) }
    Box(modifier) {
        if (!showShared) NativeFallbackTableGrid(table, source, buffer, Modifier.fillMaxSize(), onEditing = { legacyFocused = it })
        Column(Modifier.fillMaxSize().then(if (showShared) Modifier else Modifier.clearAndSetSemantics { hideFromAccessibility() })) {
            if (showShared) Row(Modifier.fillMaxWidth().height(28.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("Table", fontSize = 12.sp, modifier = Modifier.weight(1f).padding(start = 6.dp))
                Text("Edit source text", fontSize = 12.sp, modifier = Modifier.clickable { if (buffer.text == source && buffer.inlineMarkup.source == source) buffer.sourceTable = table.from }.padding(horizontal = 6.dp))
            }
            androidx.compose.ui.viewinterop.AndroidView(modifier = Modifier.fillMaxWidth().weight(1f), factory = { context ->
                android.webkit.WebView(context).apply {
                    controller.view = this
                    settings.javaScriptEnabled = true; settings.allowFileAccess = false; settings.allowContentAccess = false; settings.blockNetworkLoads = true
                    addJavascriptInterface(controller, "HickoryTable")
                    webViewClient = object : android.webkit.WebViewClient() {
                        override fun shouldOverrideUrlLoading(view: android.webkit.WebView, request: android.webkit.WebResourceRequest): Boolean = request.url.toString() != "file:///android_asset/math.html?table"
                        override fun onRenderProcessGone(view: android.webkit.WebView, detail: android.webkit.RenderProcessGoneDetail): Boolean { ready = false; controller.view = null; view.destroy(); return true }
                    }
                    loadUrl("file:///android_asset/math.html?table")
                }
            }, update = { view ->
                view.visibility = if (showShared) android.view.View.VISIBLE else android.view.View.INVISIBLE
                if (ready) view.evaluateJavascript(appearance, null)
                controller.update(table, source)
            }, onRelease = { controller.view = null; it.removeJavascriptInterface("HickoryTable"); it.stopLoading(); it.destroy() })
        }
    }
}

</ui:copy>

Attach the grid only to an inline snapshot that still matches the field. Measure its anchor and height from the transformed text's own layout, with scrolling applied once. Retiring a fold or an obsolete scan cannot leave an offset from another display revision behind. Edits into hidden source are refused before source is revealed.

The line-number gesture belongs to the retained editor. Layout can be
republished while a finger is down. Resolve the completed tap against the
latest authored source, layout and visible line, while keeping the gesture
listener attached to the same buffer.

Multiple selections render as field highlights or carets. The Edit menu opens
the existing selection-editing dialog, including linked template input, so the
first source lines and their accessibility bounds stay visible.

The Compose and Rust editors render the same completion rows and documentation.
Keep provider order when moving the selected row. Read inline documentation
immediately. When the selected row has deferred documentation, launch a
request scoped to that row and provider. A move, dismissal or changed provider
retires the effect and its result. The popup can grow while the editor keeps
native focus and its existing caret anchor. Decode the last committed
character for a trigger so a coalesced insertion such as `->` can use the
provider's `>` trigger. Read ordinary identifier input through the same
completion service.

Compose can run the input transformation before it advances the caret for
a key event. Use the end of the inserted range as the expected caret.
Request suggestions after the native edit publishes only when the expected
caret, source revision and draft still agree. A paired opener uses the actual
transformed selection inside the new delimiters. The field accepts a pair
only after completion, snippets and protected ranges have handled the input.
For keyboard and IME typing, match a one-shot event against the native
change and apply the replacement in the field's existing undo transaction.

<ui:copy id="simple-android-table-editor">
// Compose reports the new field layout after the source changes. Keep the
// mounted preview at its last measured bounds through that layout pass.
private class PreviewBounds<T> { var measured: T? = null }

@Composable private fun <T> retainPreviewBounds(current: T?): T? {
    val bounds = remember { PreviewBounds<T>() }
    if (current != null) SideEffect { bounds.measured = current }
    return current ?: bounds.measured
}

private fun TextLayoutResult.previewBounds(at: Int, length: Int): Pair<Float, Float> {
    val first = getLineForOffset(at)
    val last = getLineForOffset(at + length - 1)
    val top = getLineTop(first)
    return top to (getLineBottom(last) - top)
}

internal fun nativeCaretTrigger(typed: String, triggers: Set<String>): String? {
    if (typed.length !in 1..2) return null
    val last = typed.substring(typed.offsetByCodePoints(typed.length, -1))
    return last.takeIf { it == "." || it in triggers }
}

internal fun isNativeCompletionPrefix(typed: String): Boolean =
    typed.length in 1..2 && typed.codePoints().allMatch { Character.isLetterOrDigit(it) || it == '_'.code }

// Both Android input surfaces share ranked rows and the selected provider documentation.
@Composable internal fun NativeCaretCompletionRows(
    activeOffers: List<NativeLanguageCompletion>,
    completionRow: Int,
    callHint: NativeCallHint?,
    language: NativeLanguage?,
    chooseCompletion: (NativeLanguageCompletion) -> Unit,
) {
    val row = completionRow.coerceAtMost(activeOffers.lastIndex).coerceAtLeast(0)
    val offer = activeOffers.getOrNull(row)
    val provider = language?.caretProviderVersion
    var documentation by remember(language, provider, offer) {
        mutableStateOf(offer?.original?.let(::nativeCompletionDocumentation))
    }
    LaunchedEffect(language, provider, offer) {
        if (documentation == null && language != null && offer != null) {
            documentation = language.resolveCompletionDocumentation(offer)
        }
    }
    Surface(tonalElevation = 6.dp, shadowElevation = 4.dp, modifier = Modifier.width(280.dp).semantics { contentDescription = "Language suggestions at caret" }) {
        Column(Modifier.padding(4.dp)) {
            callHint?.let { hint ->
                val label = buildAnnotatedString {
                    append(hint.label)
                    hint.active?.let { addStyle(SpanStyle(fontWeight = FontWeight.Bold), it.first, it.last + 1) }
                }
                val active = hint.active?.let { hint.label.substring(it) }
                Text(label, modifier = Modifier.padding(6.dp).semantics {
                    if (active != null) stateDescription = active
                }, fontFamily = FontFamily.Monospace, maxLines = 3)
            }
            if (activeOffers.isNotEmpty()) {
                val rows = androidx.compose.foundation.lazy.rememberLazyListState()
                LaunchedEffect(row) {
                    if (rows.layoutInfo.visibleItemsInfo.none { it.index == row }) rows.scrollToItem(row)
                }
                LazyColumn(Modifier.heightIn(max = 220.dp), state = rows) {
                    itemsIndexed(activeOffers) { index, item ->
                        DropdownMenuItem(
                            text = { Column {
                                Text(item.displayLabel, fontFamily = FontFamily.Monospace, color = LocalIDEEditorPalette.current.token(item.kindRole))
                                if (item.displayDetail.isNotBlank()) Text(item.displayDetail, fontSize = 11.sp)
                            } },
                            modifier = if (index == row) Modifier.background(MaterialTheme.colorScheme.secondaryContainer) else Modifier,
                            onClick = { chooseCompletion(item) },
                        )
                    }
                }
            }
            documentation?.let { Text(it, modifier = Modifier.padding(6.dp), fontSize = 12.sp, maxLines = 3) }
        }
    }
}

private fun DrawScope.drawNativeDiagnosticMarks(
    layout: TextLayoutResult, marks: List<NativeDiagnosticMark>, scrollY: Float, error: Color, information: Color,
) {
    if (marks.isEmpty()) return
    val firstVisible = layout.getLineForVerticalPosition(scrollY)
    val lastVisible = layout.getLineForVerticalPosition(scrollY + size.height)
    val clip = android.graphics.Region(0, scrollY.toInt(), kotlin.math.ceil(size.width).toInt(),
        kotlin.math.ceil(scrollY + size.height).toInt())
    val region = android.graphics.Region()
    val rect = android.graphics.Rect()
    val dash = androidx.compose.ui.graphics.PathEffect.dashPathEffect(floatArrayOf(2.dp.toPx(), 2.dp.toPx()))
    for (mark in marks) {
        val first = maxOf(firstVisible, layout.getLineForOffset(mark.from))
        val last = minOf(lastVisible, layout.getLineForOffset(mark.to - 1))
        val color = when (mark.severity) {
            1 -> error
            2 -> Color(0xFFE18424)
            else -> information
        }
        for (line in first..last) {
            val from = maxOf(mark.from, layout.getLineStart(line))
            val to = minOf(mark.to, layout.getLineEnd(line, visibleEnd = true))
            if (from >= to || !region.setPath(layout.getPathForRange(from, to).asAndroidPath(), clip)) continue
            val y = minOf(layout.getLineBaseline(line) + 2.dp.toPx(), layout.getLineBottom(line) - 1.dp.toPx()) - scrollY
            if (y !in 0f..size.height) continue
            val spans = android.graphics.RegionIterator(region)
            while (spans.next(rect)) {
                drawLine(color, Offset(rect.left.toFloat(), y), Offset(rect.right.toFloat(), y),
                    strokeWidth = 1.dp.toPx(), pathEffect = dash)
            }
        }
    }
}

private data class AndroidSymbolDocumentationRequest(
    val offset: Int, val pointer: Boolean, val id: java.util.UUID = java.util.UUID.randomUUID(),
)

@OptIn(ExperimentalFoundationApi::class)
@Composable internal fun LanguageEditor(
    buffer: DocumentBuffer, debug: NativeDebugger?, modifier: Modifier = Modifier,
    recorded: AgentFenceReading? = null, reviewPatch: ((Int) -> Unit)? = null,
    recordedRun: RecordedRunActions? = null, recordedConstruction: RecordedConstructionReader? = null,
    patchCommentEngine: Engine? = null,
    showRunTerminal: ((String) -> Unit)? = null,
    buildWorkspace: Workspace? = null,
    submitMessage: (() -> Unit)? = null,
) {
    val context = androidx.compose.ui.platform.LocalContext.current
    val editorPreferences = remember(context) { context.getSharedPreferences("editor", android.content.Context.MODE_PRIVATE) }
    val enterRules = remember(context.assets) { SimpleEnterRules.load(context.assets) }
    val sourcePairs = remember(buffer) { AndroidSourcePairs() }
    val pairInput = remember(buffer) { AndroidPairInput() }
    var enterIndent by remember { mutableStateOf(editorPreferences.getString("enterIndent", "smart") ?: "smart") }
    var controlArrow by remember { mutableStateOf(editorPreferences.getString("controlArrow", "native") ?: "native") }
    var altArrow by remember { mutableStateOf(editorPreferences.getString("altArrow", "native") ?: "native") }
    var showInlayHints by remember(editorPreferences) { mutableStateOf(editorPreferences.getBoolean("inlayHints", true)) }
    DisposableEffect(editorPreferences) {
        val listener = android.content.SharedPreferences.OnSharedPreferenceChangeListener { prefs, _ ->
            enterIndent = prefs.getString("enterIndent", "smart") ?: "smart"
            controlArrow = prefs.getString("controlArrow", "native") ?: "native"
            altArrow = prefs.getString("altArrow", "native") ?: "native"
            showInlayHints = prefs.getBoolean("inlayHints", true)
        }
        editorPreferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { editorPreferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
    val editorFocus = remember(buffer) { FocusRequester() }
    DisposableEffect(buffer, editorFocus) {
        val focus: () -> Unit = { editorFocus.requestFocus(); Unit }
        buffer.focusSource = focus
        onDispose { if (buffer.focusSource === focus) buffer.focusSource = null }
    }
    val scroll = buffer.sourceScroll
    val scope = rememberCoroutineScope()
    var menu by remember { mutableStateOf(false) }
    LaunchedEffect(buffer.showSnippetTools){if(buffer.showSnippetTools){menu=true;buffer.showSnippetTools=false}}
    val editorPalette = LocalIDEEditorPalette.current
    val sourceFamily = if (isMarkdownSource(buffer.file.path)) markdownProseFamily(LocalSansMarkdownProse.current) else FontFamily.Monospace
    val authoredRanges = buffer.currentAuthorship?.ranges.orEmpty()
    val editorOutline = MaterialTheme.colorScheme.outline
    val color = MaterialTheme.colorScheme.primary
    val source = buffer.text
    val service = buffer.language
    // Compose can observe typing before the service watcher runs. Rebase here too
    // so that frame uses the cache instead of briefly showing uncolored text.
    val semantic = service?.let { rebaseNativeTokens(it.tokens, it.tokenSource, source) }.orEmpty()
    val inline = buffer.inlineMarkup
    LaunchedEffect(buffer,buffer.file.path,source,buffer.testIndex) {buffer.readTestSources()}
    LaunchedEffect(buffer,buffer.file.path,source,buffer.coverageSource) {buffer.readCoverageSource()}
    LaunchedEffect(buffer, source, recorded != null) {
        val result = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { computeInlineMarkup(source, buffer.file.path, recorded != null) }
        if (buffer.text == source) buffer.inlineMarkup = result
    }
    val selection = buffer.state.selection
    val providerVersion = service?.caretProviderVersion
    val revision = buffer.sourceRevision
    val showLandmarks = service?.supportsMinimapLandmarks == true && !buffer.isAgentDraft
    var landmarks by remember(buffer, service, providerVersion, revision, source, showLandmarks) {
        mutableStateOf(emptyList<SemanticLocation>())
    }
    LaunchedEffect(service, providerVersion, revision, source, showLandmarks) {
        if (!showLandmarks || service == null || providerVersion == null) return@LaunchedEffect
        kotlinx.coroutines.delay(250)
        landmarks = service.readMinimapLandmarks(source, revision, providerVersion)
    }
    var hasEditorFocus by remember(buffer) { mutableStateOf(false) }
    val composing = buffer.state.composition != null
    val caretReadable = hasEditorFocus && selection.collapsed && !composing && buffer.multiRanges.size < 2
    fun caretCurrent() = hasEditorFocus && buffer.multiRanges.size < 2 &&
        buffer.language === service && buffer.sourceRevision == revision &&
        buffer.state.selection == selection && buffer.state.composition == null && service?.caretProviderVersion == providerVersion
    var occurrences by remember(buffer, service, providerVersion, revision, selection, caretReadable) { mutableStateOf(emptyList<NativeOccurrence>()) }
    var signatureRequest by remember(buffer) { mutableIntStateOf(0) }
    val observedSignatureRequest = signatureRequest
    var callHint by remember(buffer, service, providerVersion, revision, selection, caretReadable) { mutableStateOf<NativeCallHint?>(null) }
    LaunchedEffect(buffer, service, providerVersion, revision, selection, caretReadable) {
        if (!caretReadable || service == null) return@LaunchedEffect
        kotlinx.coroutines.delay(125)
        val reply = service.readOccurrences(source, selection.start)
        if (caretCurrent()) occurrences = reply
    }
    // Explicit refresh owns only the signature request. Completion rows and occurrence marks keep their context.
    LaunchedEffect(buffer, service, providerVersion, revision, selection, caretReadable, observedSignatureRequest) {
        if (!caretReadable || service == null) return@LaunchedEffect
        kotlinx.coroutines.delay(125)
        val reply = service.readCallHint(source, selection.start)
        if (hasEditorFocus && signatureRequest == observedSignatureRequest && caretCurrent()) callHint = reply
    }

    var completionInput by remember(buffer) { mutableStateOf<Triple<String, TextRange, String?>?>(null) }
    var completionRow by remember(buffer, completionInput) { mutableStateOf(0) }
    DisposableEffect(buffer, recorded?.draft) {
        val completeAtCaret: () -> Unit = {
            if (buffer.language != null && !buffer.readOnly && !buffer.saving && buffer.state.composition == null) {
                buffer.focusSource?.invoke()
                completionInput = Triple(buffer.text, buffer.state.selection, null)
            }
        }
        val showSignature: () -> Unit = {
            if (buffer.language != null && buffer.state.selection.collapsed &&
                buffer.state.composition == null && buffer.multiRanges.size < 2) {
                buffer.focusSource?.invoke()
                signatureRequest++
            }
        }
        if (recorded?.draft != false) {
            buffer.showCaretCompletions = completeAtCaret
            buffer.showCaretSignature = showSignature
        }
        onDispose {
            if (buffer.showCaretCompletions === completeAtCaret) buffer.showCaretCompletions = null
            if (buffer.showCaretSignature === showSignature) buffer.showCaretSignature = null
        }
    }
    val activeOffers = if (completionInput != null && hasEditorFocus && !composing && !buffer.readOnly && !menu)
        service?.suggestions.orEmpty().filter { it.source == source && it.selection == selection && it.sourceRevision == revision }
    else emptyList()
    LaunchedEffect(completionInput, service, providerVersion, hasEditorFocus, source, selection, composing) {
        val input = completionInput ?: return@LaunchedEffect
        if (!hasEditorFocus || composing || source != input.first || selection != input.second || buffer.readOnly) {
            completionInput = null
            return@LaunchedEffect
        }
        kotlinx.coroutines.delay(100)
        service?.complete(input.third, atCaret = true)
    }
    val punctuationPattern = remember { Regex("[\\p{P}\\p{S}]") }
    var heldPunctuation by remember(buffer) { mutableStateOf<Pair<NativeLanguageCompletion, String>?>(null) }
    fun restoreHeldPunctuation() {
        val (item, character) = heldPunctuation ?: return
        heldPunctuation = null
        service?.cancelCompletion()
        if (service?.canAcceptCompletion(item) == true) {
            val at = item.selection.start
            if (buffer.snippets.isActive) buffer.snippets.applyInput(item.source, at, at, character)
            else buffer.applySourceEdits(listOf(NativeSourceEdit(at, at, character)), item.source, TextRange(at + character.length))
        }
    }
    fun chooseCompletion(item: NativeLanguageCompletion, insertAtCaret: Boolean = true, punctuation: String? = null) {
        completionInput = null
        val held = punctuation?.let { item to it }
        heldPunctuation = held
        scope.launch {
            kotlinx.coroutines.yield()
            if (held != null && heldPunctuation !== held) return@launch
            val applied = service?.accept(item, insertAtCaret = insertAtCaret, punctuation = punctuation) == true
            if (held != null && heldPunctuation === held) {
                if (applied) {
                    heldPunctuation = null
                    if (hasEditorFocus && (held.second == "." || held.second in service?.completionTriggers.orEmpty()))
                        completionInput = Triple(buffer.text, buffer.state.selection, held.second)
                } else restoreHeldPunctuation()
            }
        }
    }
    fun moveOccurrence(forward: Boolean): Boolean {
        if (!caretCurrent()) return false
        val target = nativeOccurrenceTarget(occurrences, selection.start, forward) ?: return false
        buffer.state.edit { this.selection = TextRange(target.from) }
        buffer.advanceSourceRevision()
        return true
    }
    // The accessibility action and hardware shortcut share a current-source
    // lookup. The action can outlive the semantics node that exposed it.
    fun currentCaretLink(): InlineLink? {
        val range = buffer.state.selection
        if (buffer.state.composition != null || buffer.followWorkspaceLink == null) return null
        return buffer.inlineMarkup.linkAtCaret(buffer.text, range.min, range.max)
    }
    fun followCaretLink(link: InlineLink): Boolean {
        val follow = buffer.followWorkspaceLink ?: return false
        if (currentCaretLink() != link) return false
        follow(link.href)
        return true
    }
    val caretLink = currentCaretLink()
    val folds = buffer.activeFolds()
    val presentation = remember(inline, source) { tablePresentation(inline, source) }
    val tables = if (!buffer.tableSourceVisible) inlineTables(presentation).filter { it.from != buffer.sourceTable }.map { table -> buffer.tableHeights[table.from]?.let { height -> table.copy(visibleRows = kotlin.math.ceil(height / (13f * LocalDensity.current.fontScale.coerceAtLeast(.1f))).toInt()) } ?: table } else emptyList()
    val diagrams = if (!buffer.tableSourceVisible) presentation.diagrams.filter { it.from != buffer.sourceTable } else emptyList()
    val equations = presentation.equations
    // Offsets belong to the current projection. A typesetter is mounted for
    // a formula and its occurrence, so a shift keeps the measured view alive.
    val equationKeys = remember(equations) {
        val counts = mutableMapOf<Pair<String, Boolean>, Int>()
        equations.associate { equation ->
            val content = equation.body to equation.displayBlock
            equation.from to (content to counts.merge(content, 1, Int::plus))
        }
    }
    val availableEquations = equations.filter { equation ->
        folds.none { it.from < equation.renderedTo && it.to > equation.renderedFrom }
    }
    val exposedEquation = buffer.exposedEquation
    val previews = availableEquations.filter { it.from != exposedEquation }
    val readyMath = remember(buffer) { mutableStateMapOf<Pair<Pair<String, Boolean>, Int?>, Boolean>() }
    // Use one readiness snapshot for both the source alignment and the replacements
    // so a WebView callback cannot update one without the other.
    val (renderedEquations, sourceEquations) = availableEquations.partition {
        it.from != exposedEquation && readyMath[equationKeys.getValue(it.from)] == true
    }
    val hiddenRanges = editorReplacements(folds, tables, diagrams = diagrams, renderedEquations = renderedEquations)
    val outputs = buffer.recordedOutputPlacements() +
        buffer.terminalOutput.takeIf { buffer.terminalOutputRevision == buffer.sourceRevision }.orEmpty()
    val blockLines = presentation.renderedBlockLines(selection.start.takeIf { selection.collapsed })
    val replacements = editorReplacements(folds, tables, source, diagrams, previews, outputs,
        fontScale = LocalDensity.current.fontScale, renderedEquations = renderedEquations,
        markdown = blockLines.flatMap { it.markers }, proseBreaks = presentation.proseBreaks)
    val display = editorDisplay(source, replacements)
    val diagnostics = service?.diagnosticMarks.orEmpty()
    val displayDiagnostics = remember(diagnostics, hiddenRanges, replacements) {
        diagnostics.mapNotNull { mark ->
            if (hiddenRanges.any { it.from < mark.to && mark.from < it.to }) return@mapNotNull null
            val from = editorDisplayOffset(mark.from, replacements)
            val to = editorDisplayOffset(mark.to, replacements)
            if (from < to) mark.copy(from = from, to = to) else null
        }
    }
    val diagnosticError = MaterialTheme.colorScheme.error
    val diagnosticInfo = MaterialTheme.colorScheme.onSurfaceVariant
    var textLayout by remember(buffer) { mutableStateOf<TextLayoutResult?>(null) }
    var symbolRequest by remember(buffer, service, providerVersion, revision, source, selection, composing) {
        mutableStateOf<AndroidSymbolDocumentationRequest?>(null)
    }
    var symbolText by remember(symbolRequest) { mutableStateOf<String?>(null) }
    fun documentationCurrent(request: AndroidSymbolDocumentationRequest) =
        symbolRequest == request && buffer.language === service && service?.caretProviderVersion == providerVersion &&
            buffer.text == source && buffer.sourceRevision == revision && buffer.state.selection == selection &&
            buffer.state.composition == null && !buffer.resourceDeleted
    fun showSymbolDocumentation(offset: Int = selection.min, pointer: Boolean = false): Boolean {
        if (service == null || buffer.language !== service || composing || buffer.resourceDeleted ||
            heldPunctuation != null || offset !in 0..source.length) return false
        if (pointer && (menu || completionInput != null || callHint != null || symbolRequest?.pointer == false)) return false
        if (!pointer) {
            completionInput = null
            service.cancelCompletion()
        }
        if (!pointer || symbolRequest?.offset != offset) symbolRequest = AndroidSymbolDocumentationRequest(offset, pointer)
        return true
    }
    LaunchedEffect(symbolRequest) {
        val request = symbolRequest ?: return@LaunchedEffect
        if (request.pointer) kotlinx.coroutines.delay(350)
        if (!documentationCurrent(request)) return@LaunchedEffect
        val answer = service?.readSymbolDocumentation(source, request.offset)
        if (documentationCurrent(request)) {
            if (request.pointer && answer == null) symbolRequest = null
            else symbolText = answer ?: "No documentation at this position"
        }
    }
    val pointerDocumentation by rememberUpdatedState<(Offset?) -> Unit> { point ->
        val layout = textLayout
        val glyph = if (point == null || layout?.layoutInput?.text?.text != display) null else {
            val hit = point.copy(y = point.y + scroll.value)
            val near = layout.getOffsetForPosition(hit)
            listOf(near, near - 1).firstOrNull { index ->
                display.getOrNull(index)?.let { it.isLetterOrDigit() || it == '_' || it == '$' } == true &&
                    layout.getBoundingBox(index).contains(hit)
            }?.let { editorSourceOffset(it, replacements) }
                ?.takeUnless { offset -> hiddenRanges.any { offset in it.from until it.to } }
        }
        if (glyph != null) showSymbolDocumentation(glyph, pointer = true)
        else if (symbolRequest?.pointer == true) symbolRequest = null
    }
    LaunchedEffect(scroll.value) {
        if (symbolRequest?.pointer == true) symbolRequest = null
    }
    val inlaysEnabled = showInlayHints && service?.supportsInlineHints == true && !buffer.isAgentDraft && !composing
    val inlayIndex by produceState<Pair<String, List<Int>>?>(null, source, inlaysEnabled) {
        value = if (inlaysEnabled) kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
            source to nativeLanguageLineStarts(source)
        } else null
    }
    val inlayStarts = inlayIndex?.takeIf { it.first == source }?.second
    val inlayRows = textLayout?.takeIf { inlaysEnabled && it.layoutInput.text.text == display && scroll.viewportSize > 0 }
        ?.let { layout -> inlayStarts?.let { starts ->
            val first = layout.getLineForVerticalPosition(scroll.value.toFloat())
            val last = layout.getLineForVerticalPosition(scroll.value + scroll.viewportSize.toFloat())
            inlineLineAt(editorSourceOffset(layout.getLineStart(first), replacements), starts)..
                inlineLineAt(editorSourceOffset(layout.getLineEnd(last), replacements), starts)
        } }
    var inlineHints by remember(buffer, service, providerVersion, revision, source, inlayRows) { mutableStateOf(emptyMap<Int, String>()) }
    LaunchedEffect(service, providerVersion, revision, source, inlayRows, inlayStarts) {
        if (service == null || providerVersion == null || inlayRows == null || inlayStarts == null) return@LaunchedEffect
        kotlinx.coroutines.delay(220)
        inlineHints = service.readVisibleInlays(source, revision, providerVersion, inlayStarts, inlayRows)
    }
    val inlayPaint = remember { Paint(Paint.ANTI_ALIAS_FLAG).apply { typeface = Typeface.MONOSPACE } }
    val inlayColor = MaterialTheme.colorScheme.onSurfaceVariant.toArgb()
    // Observe the native text field's gestures without taking over its caret or IME.
    val restoreEquationAt by rememberUpdatedState<(Offset) -> Boolean> { point ->
        val layout = textLayout
        val equation = equations.firstOrNull { it.from == buffer.exposedEquation }
        if (layout == null || inline.source != source || layout.layoutInput.text.text != display || buffer.text != source || buffer.state.composition != null) false
        else {
            val at = editorSourceOffset(layout.getOffsetForPosition(point.copy(y = point.y + scroll.value)), replacements)
            val link = inline.links.firstOrNull { at in it.from until it.to }
            if (equation != null && at in equation.renderedFrom until equation.renderedTo) {
                buffer.exposedEquation = null; true
            } else if (link != null && buffer.followWorkspaceLink != null) {
                buffer.followWorkspaceLink?.invoke(link.href); true
            } else false
        }
    }
    val paused = if (debug?.positionSourceMatches(buffer) == true) debug.line(buffer.file.path) else null
    val pauseColor = MaterialTheme.colorScheme.primary.copy(alpha = .14f)
    LaunchedEffect(buffer.debugReveal) { if (buffer.debugReveal != null&&buffer.debugRevealCurrent()&&buffer.debugRevealSource==buffer.text) buffer.clearFolds() }
    LaunchedEffect(buffer.debugReveal, textLayout) {
        val request = buffer.debugReveal ?: return@LaunchedEffect
        if(!buffer.debugRevealCurrent()||buffer.debugRevealSource!=buffer.text){if(buffer.debugReveal==request)buffer.debugReveal=null;return@LaunchedEffect}
        val layout = textLayout ?: return@LaunchedEffect
        val offset = debugLineOffset(source, request.first) ?: return@LaunchedEffect
        if (layout.layoutInput.text.text == source && buffer.text == source) {
            scroll.scrollTo(layout.getLineTop(layout.getLineForOffset(offset)).toInt().coerceAtLeast(0))
            if (buffer.debugReveal == request) buffer.debugReveal = null
        }
    }
    val keywords = remember { Regex("\\b(func|fun|fn|let|val|var|const|class|struct|import|return|if|else|true|false|def)\\b") }
    val highlighting by produceState<Pair<String, List<IntRange>>>("" to emptyList(), source) {
        value = source to kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
            if (source.length <= 200_000) keywords.findAll(source).map { it.range }.toList() else emptyList()
        }
    }
    val lexical = rebaseNativeTokens(highlighting.second.map { NativeLanguageSpan(it.first, it.last + 1, "keyword") }, highlighting.first, source)
    val specificationPassages = buffer.currentSpecificationPassages
    val specificationStarts = remember(specificationPassages) { specificationPassages.groupBy { it.first } }
    val specificationRanges = remember<List<Pair<Int, Int>>>(source, specificationPassages) {
        if (specificationPassages.isEmpty()) emptyList() else {
            val boundaries = specificationPassages.flatMap { listOf(it.first, it.last + 1) }.toSet()
            val offsets = HashMap<Int, Int>()
            var line = 0
            var offset = 0
            while (offset <= source.length && offsets.size < boundaries.size) {
                if (line in boundaries) offsets[line] = offset
                val next = source.indexOf('\n', offset)
                if (next < 0) break
                offset = next + 1
                line++
            }
            val ranges = specificationPassages.mapNotNull { row ->
                offsets[row.first]?.let { it to (offsets[row.last + 1] ?: source.length) }
            }.sortedBy { it.first }
            buildList<Pair<Int, Int>> {
                for (range in ranges) {
                    val prior = lastOrNull()
                    if (prior != null && range.first <= prior.second) {
                        this[lastIndex] = prior.first to maxOf(prior.second, range.second)
                    } else add(range)
                }
            }
        }
    }
    val specificationWarmth = Color(0xFFBC7B24).copy(alpha = .09f)
    val specificationMark = Color(0xFFB7731C)
    val wheelScale = with(LocalDensity.current) { 64.dp.toPx() }
    val nestedWheelRanges by rememberUpdatedState((tables.map { it.from to it.to } + diagrams.map { it.from to it.to }).mapNotNull { (from, to) ->
        val layout = textLayout ?: return@mapNotNull null
        if (layout.layoutInput.text.text != display) return@mapNotNull null
        val first = layout.getLineForOffset(editorDisplayOffset(from, replacements))
        val last = layout.getLineForOffset(editorDisplayOffset(to, replacements).coerceAtMost(display.length))
        (layout.getLineTop(first) - scroll.value) to (layout.getLineBottom(last) - scroll.value)
    })
    Box(modifier.background(editorPalette.background)) {
        // Keep the editor's wheel recipient across gestures at the same
        // pointer position. Floating forms are siblings of this row, so
        // their WebView gets the wheel without the editor consuming it.
        Row(Modifier.fillMaxSize().pointerInput(buffer) {
            var pointer: Offset? = null
            var documentOwns: Boolean? = null
            awaitPointerEventScope {
                while (true) {
                    val event = awaitPointerEvent(androidx.compose.ui.input.pointer.PointerEventPass.Initial)
                    val change = event.changes.firstOrNull() ?: continue
                    if (pointer != change.position) { documentOwns = null; pointer = change.position }
                    if (event.type == androidx.compose.ui.input.pointer.PointerEventType.Scroll) {
                        if (documentOwns == null) documentOwns = nestedWheelRanges.none { change.position.y >= it.first && change.position.y <= it.second }
                        if (documentOwns == true) {
                            val delta = change.scrollDelta.y * wheelScale
                            event.changes.forEach { it.consume() }
                            scope.launch { scroll.scrollTo((scroll.value + delta).toInt().coerceIn(0, scroll.maxValue)) }
                        }
                    }
                }
            }
        }) {
            BoxWithConstraints(Modifier.width(24.dp).fillMaxHeight().clipToBounds()) {
                val density = LocalDensity.current
                val layout = textLayout
                val headers = simpleFoldRanges(source, buffer.file.path.substringAfterLast('.').lowercase() in listOf("md", "markdown")).associateBy { it.line }
                val height = with(density) { maxHeight.toPx() }
                if (layout != null && layout.layoutInput.text.text == display) {
                    val first = layout.getLineForVerticalPosition(scroll.value.toFloat())
                    val last = layout.getLineForVerticalPosition(scroll.value + height)
                    for (visual in first..last) {
                        val offset = editorSourceOffset(layout.getLineStart(visual), replacements)
                        if (layout.getLineStart(visual) != editorDisplayOffset(offset, replacements)) continue
                        if (offset > 0 && source[offset - 1] != '\n') continue
                        val line = source.take(offset).count { it == '\n' }
                        if (line !in headers) continue
                        val top = layout.getLineTop(visual) - scroll.value + with(density) { 8.dp.toPx() }
                        if (top < 0 || top > height) continue
                        val folded = line in buffer.foldedLines
                        Text(if (folded) "+" else "−", fontSize = 13.sp,
                            modifier = Modifier.offset { IntOffset(0, top.toInt()) }.width(24.dp).height(18.dp)
                                .clickable { buffer.toggleFold(line) }.semantics { contentDescription = "${if (folded) "Unfold" else "Fold"} line ${line + 1}" })
                    }
                }
            }
            val numberColor = editorPalette.gutter
            val numberPaint = remember { Paint(Paint.ANTI_ALIAS_FLAG).apply {
                typeface = Typeface.MONOSPACE; textAlign = Paint.Align.RIGHT
            } }
            val lineNumberPadding = with(LocalDensity.current) { 8.dp.toPx() }
            val toggleBreakpointAtPoint by rememberUpdatedState<(Float) -> Unit> { y ->
                val layout = textLayout
                if (layout != null && layout.layoutInput.text.text == display && buffer.text == source) {
                    val visual = layout.getLineForVerticalPosition(y + scroll.value - lineNumberPadding)
                    val offset = editorSourceOffset(layout.getLineStart(visual), replacements)
                    val snapshot = buffer.inlineMarkup
                    val line = if (snapshot.source == source) inlineLineAt(offset, snapshot.lineStarts) else source.take(offset).count { it == '\n' }
                    val candidate = if (snapshot.source == source) snapshot.debug.code[line] else if (recorded == null) inlineDebugPath(source, buffer.file.path, line) else null
                    if (candidate != null) debug?.toggle(buffer, line)
                }
            }
            Canvas(Modifier.width((maxOf(3, (source.count { it == '\n' } + 1).toString().length) * 8 + 12).dp)
                .fillMaxHeight().clipToBounds().pointerInput(buffer) {
                    detectTapGestures { point -> toggleBreakpointAtPoint(point.y) }
                }) {
                val layout = textLayout
                if (layout != null && layout.layoutInput.text.text == display) {
                    numberPaint.color = numberColor.toArgb(); numberPaint.textSize = 13.sp.toPx()
                    val first = layout.getLineForVerticalPosition((scroll.value - 8.dp.toPx()).coerceAtLeast(0f))
                    val last = layout.getLineForVerticalPosition(scroll.value + size.height)
                    // Wrapped rows share a logical number; only draw at the logical start.
                    for (visual in first..last) {
                        val offset = editorSourceOffset(layout.getLineStart(visual), replacements)
                        if (layout.getLineStart(visual) != editorDisplayOffset(offset, replacements)) continue
                        if ((offset == 0 || source[offset - 1] == '\n') && offset - 1 !in presentation.proseBreaks) {
                            val logical = (if (inline.source == source) inlineLineAt(offset, inline.lineStarts) else source.take(offset).count { it == '\n' }) + 1
                            val baseline = layout.getLineBaseline(visual) - scroll.value + 8.dp.toPx()
                            val specification = specificationStarts[logical - 1]?.firstOrNull()
                            numberPaint.isFakeBoldText = specification != null
                            drawContext.canvas.nativeCanvas.drawText(logical.toString(), size.width - 6.dp.toPx(), baseline, numberPaint)
                            numberPaint.isFakeBoldText = false
                            if (specification != null) {
                                val right = size.width - 6.dp.toPx()
                                val left = right - numberPaint.measureText(logical.toString())
                                val y = baseline + 2.dp.toPx()
                                val effect = if (specification.status == "unknown")
                                    androidx.compose.ui.graphics.PathEffect.dashPathEffect(floatArrayOf(1.dp.toPx(), 2.dp.toPx())) else null
                                drawLine(numberColor, Offset(left, y), Offset(right, y), 1.dp.toPx(), pathEffect = effect)
                                if (specification.status == "uncovered") drawLine(numberColor,
                                    Offset(left, y + 2.dp.toPx()), Offset(right, y + 2.dp.toPx()), 1.dp.toPx())
                            }
                            val mark = debug?.breakpoints?.get(buffer.file.path)?.firstOrNull { it.optInt("line", -1) == logical - 1 }
                            if (mark != null) {
                                numberPaint.color = android.graphics.Color.RED
                                val glyph = when (mark.optString("state")) { "refused" -> "○"; "bound" -> "●"; else -> "◌" }
                                drawContext.canvas.nativeCanvas.drawText(glyph, 12.dp.toPx(), baseline, numberPaint)
                                numberPaint.color = numberColor.toArgb()
                            }
                        }
                    }
                }
            }
            Box(Modifier.weight(1f).fillMaxHeight().clipToBounds()) {
            val selectionColors = androidx.compose.foundation.text.selection.TextSelectionColors(editorPalette.foreground, editorPalette.selection)
            CompositionLocalProvider(androidx.compose.foundation.text.selection.LocalTextSelectionColors provides selectionColors) {
            SourceSnippetInputSession(buffer, pairInput) {
            BasicTextField(state = buffer.state, readOnly = buffer.readOnly,
                scrollState = scroll,
                cursorBrush = androidx.compose.ui.graphics.SolidColor(editorPalette.foreground),
                inputTransformation = InputTransformation {
                    val pairKey = pairInput.take(originalSelection, buffer.sourceRevision)
                    var pairApplied = false
                    if (changes.changeCount == 1 && originalSelection.collapsed && !buffer.snippets.inMarkedInput &&
                        buffer.state.composition == null && service != null && buffer.multiRanges.size < 2) {
                        val old = changes.getOriginalRange(0)
                        val changed = changes.getRange(0)
                        val typed = asCharSequence().subSequence(changed.min, changed.max).toString()
                        val at = originalSelection.start
                        if (old.collapsed && old.start == at && typed.isNotEmpty() &&
                            hiddenRanges.none { at in it.from until it.to }) {
                            val held = heldPunctuation
                            val offer = activeOffers.getOrNull(completionRow)
                            if (held != null && service.canAcceptCompletion(held.first)) {
                                heldPunctuation = null
                                service.cancelCompletion()
                                replace(changed.min, changed.max, held.second + typed)
                                this.selection = TextRange(changed.max + held.second.length)
                            } else if (offer != null && service.canAcceptCompletion(offer) && punctuationPattern.matches(typed)) {
                                val characters = offer.original?.optJSONArray("commitCharacters")
                                if (characters != null && (0 until characters.length()).any { characters.opt(it) == typed }) {
                                    revertAllChanges()
                                    chooseCompletion(offer, punctuation = typed)
                                    return@InputTransformation
                                }
                            }
                        }
                    }
                    val snippetBefore=buffer.snippets.captureBefore(originalText,originalSelection)
                    val hiddenEquation = renderedEquations.firstOrNull { equation ->
                        (0 until changes.changeCount).any { index ->
                            val range = changes.getOriginalRange(index)
                            range.min < equation.renderedTo && range.max > equation.renderedFrom ||
                                range.collapsed && range.min in equation.renderedFrom until equation.renderedTo
                        }
                    }
                    if (hiddenEquation != null) {
                        buffer.exposedEquation = hiddenEquation.from
                        revertAllChanges()
                        return@InputTransformation
                    }
                    val hiddenEdit = (0 until changes.changeCount).any { index ->
                        val changed = changes.getOriginalRange(index)
                        hiddenRanges.any { range -> changed.min < range.to && changed.max > range.from || changed.collapsed && changed.min in range.from until range.to }
                    }
                    var parallelInput: Int? = null
                    if (hiddenEdit) { revertAllChanges(); scope.launch { buffer.tableSourceVisible = true } }
                    else if (buffer.snippets.inMarkedInput) {
                        // The IME owns provisional candidates. Reflect only
                        // after its native commit and exact source admission.
                    }
                    else if (changes.changeCount == 1 && buffer.state.composition == null && buffer.snippets.parallel != null) {
                        val old = changes.getOriginalRange(0)
                        val change = changes.getRange(0)
                        val inserted = asCharSequence().subSequence(change.min, change.max).toString()
                        val linked = buffer.snippets.planParallelInput(originalText.toString(), old.min, old.max, inserted)
                        val next = linked?.change
                        if (next != null && next.edits.none { edit ->
                                hiddenRanges.any { edit.from < it.to && edit.to > it.from || edit.from == edit.to && edit.from in it.from until it.to }
                            }) {
                            revertAllChanges()
                            next.edits.asReversed().forEach { replace(it.from, it.to, it.text) }
                            val selected = next.state.selections[next.state.primaryIndex]
                            this.selection = TextRange(selected.from, selected.to)
                            buffer.snippets.stage(null, next.state)
                            parallelInput = buffer.snippets.intent
                        } else if (linked != null && next == null) {
                            revertAllChanges()
                            this.selection = originalSelection
                            scope.launch { kotlinx.coroutines.yield(); buffer.snippets.reportInputRefusal() }
                        } else buffer.snippets.stage(null)
                    }
                    else if (changes.changeCount == 1 && buffer.state.composition == null && !buffer.readOnly && buffer.multiRanges.size < 2) {
                        val linked=applySourceSnippetInput(buffer,prepare={text,from,to,inserted->
                            if(inserted=="\n"&&TextRange(from,to)==originalSelection){val plan=smartEnter(text,from,to,buffer.file.path,simpleIndent(text),enterIndent,enterRules);SnippetPrimaryEdit(NativeSourceEdit(plan.from,plan.to,plan.text),plan.caret)}
                            else SnippetPrimaryEdit(NativeSourceEdit(from,to,inserted))
                        },canReflect={edit->hiddenRanges.none{edit.from<it.to&&edit.to>it.from||edit.from==edit.to&&edit.from in it.from until it.to}},refused={scope.launch{kotlinx.coroutines.yield();buffer.snippets.reportInputRefusal()}},publish={expected->scope.launch{kotlinx.coroutines.yield();buffer.snippets.publish(expected)}})
                        if(!linked){
                        val original = changes.getOriginalRange(0)
                        val changed = changes.getRange(0)
                        val inserted = asCharSequence().subSequence(changed.min, changed.max).toString()
                        val nativeEdit = NativeSourceEdit(original.min, original.max, inserted)
                        val pairing = if (enterRules != null && !buffer.saving && !buffer.resourceDeleted &&
                            !buffer.snippets.isActive && pairKey?.matches(originalSelection, nativeEdit) == true &&
                            sourcePairs.mayHandle(inserted.takeUnless(String::isEmpty))) {
                            sourcePairs.prepare(originalText.toString(), buffer.file.path, originalSelection, nativeEdit, enterRules)
                        } else null
                        val pairEdit = pairing?.edit
                        if (pairing != null && (pairEdit == null ||
                                hiddenRanges.none { pairEdit.from < it.to && pairEdit.to > it.from } &&
                                renderedEquations.none { pairEdit.from < it.renderedTo && pairEdit.to > it.renderedFrom })) {
                            revertAllChanges()
                            if (pairEdit != null) replace(pairEdit.from, pairEdit.to, pairEdit.text)
                            this.selection = pairing.selection
                            pairApplied = true
                        } else if (pairing != null) {
                            sourcePairs.clear()
                        } else if (inserted == "\n" && original == originalSelection) {
                            val source = originalText.toString()
                            val plan = smartEnter(source, original.min, original.max, buffer.file.path, simpleIndent(source), enterIndent, enterRules)
                            if (hiddenRanges.none { plan.from < it.to && plan.to > it.from || plan.from == plan.to && plan.from in it.from until it.to }) {
                                revertAllChanges(); replace(plan.from, plan.to, plan.text); this.selection = TextRange(plan.caret)
                            } else revertAllChanges()
                        } else if (inserted.isEmpty() && originalSelection.collapsed && original.length == 1 && original.max == originalSelection.end) {
                            val start = simpleBackspaceStart(originalText.toString(), original.max)
                            if (start != null && start < original.min && hiddenRanges.none { start < it.to && original.max > it.from }) {
                                replace(start, changed.min, "")
                            }
                        }
                    }
                    }
                    if (changes.changeCount > 0) buffer.advanceAgentDraftRevision()
                    if (changes.changeCount > 0 || this.selection != originalSelection) {
                        buffer.advanceSourceRevision(false)
                        scope.launch { buffer.publishSourceRevision() }
                    }
                    if (changes.changeCount == 1 && !buffer.snippets.isActive) {
                        val original = changes.getOriginalRange(0)
                        val range = changes.getRange(0)
                        val typed = if (pairApplied) (pairKey as? AndroidPairKey.Insert)?.text.orEmpty()
                            else asCharSequence().subSequence(range.min, range.max).toString()
                        val trigger = nativeCaretTrigger(typed, service?.completionTriggers.orEmpty())
                        if (original.min == originalSelection.min && original.max == originalSelection.max &&
                            (trigger != null || isNativeCompletionPrefix(typed))) {
                            val draft = asCharSequence().toString()
                            val caret = if (pairApplied) this.selection else TextRange(range.max)
                            val inputRevision = buffer.sourceRevision
                            scope.launch {
                                kotlinx.coroutines.yield()
                                if (buffer.sourceRevision == inputRevision && buffer.text == draft &&
                                    buffer.state.selection == caret && buffer.state.composition == null &&
                                    !buffer.snippets.inMarkedInput) {
                                    completionInput = Triple(draft, caret, trigger)
                                }
                            }
                        }
                    }
                    if(buffer.snippets.retainsMarkedInput) buffer.snippets.observeMarkedInput(asCharSequence().toString())
                    else buffer.snippets.finishTextChange(snippetBefore,asCharSequence(),selection)
                    // Retire display state after the input transaction, outside its receiver.
                    scope.launch {
                        kotlinx.coroutines.yield()
                        buffer.snippets.sourceChanged(buffer.text)
                        buffer.clearFolds()
                        if (parallelInput != null) buffer.snippets.publishParallelInput(parallelInput!!)
                        else if (!buffer.applyingMulti && buffer.snippets.parallel == null) buffer.clearMulti()
                    }
                },
                onTextLayout = { getResult -> textLayout = getResult() },
                outputTransformation = OutputTransformation {
                    if (toString() != source) return@OutputTransformation
                    replacements.asReversed().forEach { replace(it.from, it.to, it.text) }
                    fun displaySpan(style: SpanStyle, from: Int, to: Int) {
                        val start = editorDisplayOffset(from, replacements)
                        val end = editorDisplayOffset(to, replacements)
                        if (start >= end) return
                        addStyle(style, start, end)
                        if (style.color == androidx.compose.ui.graphics.Color.Unspecified) return
                        val faded = style.copy(color = style.color.copy(alpha = style.color.alpha * recordedAgentOpacity))
                        var index = authoredRanges.partitionPoint { it.last < from }
                        while (index < authoredRanges.size && authoredRanges[index].first < to) {
                            val range = authoredRanges[index++]
                            val fadedStart = editorDisplayOffset(maxOf(from, range.first), replacements)
                            val fadedEnd = editorDisplayOffset(minOf(to, range.last + 1), replacements)
                            if (fadedStart < fadedEnd) addStyle(faded, fadedStart, fadedEnd)
                        }
                    }
                    authoredRanges.forEach { range ->
                        val start = editorDisplayOffset(range.first, replacements)
                        val end = editorDisplayOffset(range.last + 1, replacements)
                        if (start < end) addStyle(SpanStyle(color = editorPalette.foreground.copy(alpha = recordedAgentOpacity)), start, end)
                    }
                    if (paused != null) {
                        val start = debugLineOffset(source, paused)
                        if (start != null) displaySpan(SpanStyle(background = pauseColor), start, source.indexOf('\n', start).let { if (it < 0) source.length else it })
                    }
                    lexical.forEach { token ->
                        displaySpan(SpanStyle(color = editorPalette.token(token.kind)), token.from, token.to)
                    }
                    semantic.forEach { token -> displaySpan(SpanStyle(color = editorPalette.token(token.kind)), token.from, token.to) }
                    occurrences.forEach { occurrence ->
                        if (hiddenRanges.none { it.from < occurrence.to && it.to > occurrence.from })
                            displaySpan(SpanStyle(background = color.copy(alpha = if (occurrence.write) .28f else .15f)),
                                occurrence.from, occurrence.to)
                    }
                    presentation.marks.forEach { mark ->
                        if (mark.kind.startsWith("syntax-") && semantic.any { it.from < mark.to && it.to > mark.from }) return@forEach
                        val style = when (mark.kind) {
                            "link" -> SpanStyle(color = editorPalette.token("link"), textDecoration = androidx.compose.ui.text.style.TextDecoration.Underline)
                            "heading" -> SpanStyle(fontSize = maxOf(14, 25 - mark.level * 2).sp, fontWeight = FontWeight.SemiBold)
                            "syntax-keyword", "syntax-string", "syntax-number", "syntax-comment" ->
                                SpanStyle(color = editorPalette.token(mark.kind))
                            "strong" -> SpanStyle(fontWeight = FontWeight.Bold)
                            "diff-add" -> SpanStyle(background = androidx.compose.ui.graphics.Color(0x2233aa55))
                            "diff-remove" -> SpanStyle(background = androidx.compose.ui.graphics.Color(0x22dd3344))
                            "em", "math" -> SpanStyle(fontStyle = FontStyle.Italic)
                            else -> SpanStyle(fontFamily = FontFamily.Monospace)
                        }
                        displaySpan(style, mark.from, mark.to)
                        // A larger heading can share clearance with neighbouring
                        // empty rows. The paragraph's baseline stays centred on
                        // the usual 18sp row instead of moving following text.
                        if (mark.kind == "heading" && mark.from > 0 && mark.to < source.length) {
                            val previous = source.lastIndexOf('\n', mark.from - 2) + 1
                            val following = source.indexOf('\n', mark.to)
                            val followingEnd = if (following < 0) -1 else source.indexOf('\n', following + 1).let { if (it < 0) source.length else it }
                            if (following >= 0 && source.substring(previous, mark.from - 1).isBlank() &&
                                source.substring(following + 1, followingEnd).isBlank()) {
                                val start = editorDisplayOffset(mark.from, replacements)
                                val end = editorDisplayOffset(following + 1, replacements)
                                if (start < end) addStyle(androidx.compose.ui.text.ParagraphStyle(
                                    lineHeight = 18.sp,
                                    lineHeightStyle = androidx.compose.ui.text.style.LineHeightStyle(
                                        androidx.compose.ui.text.style.LineHeightStyle.Alignment.Center,
                                        androidx.compose.ui.text.style.LineHeightStyle.Trim.None,
                                        androidx.compose.ui.text.style.LineHeightStyle.Mode.Fixed)), start, end)
                            }
                        }
                    }
                    for (equation in sourceEquations) {
                        if (!equation.displayBlock) continue
                        val from = source.lastIndexOf('\n', equation.renderedFrom - 1) + 1
                        val to = source.indexOf('\n', equation.renderedTo).let { if (it < 0) source.length else it + 1 }
                        val displayFrom = editorDisplayOffset(from, replacements)
                        val displayTo = editorDisplayOffset(to, replacements)
                        if (displayTo > displayFrom) addStyle(androidx.compose.ui.text.ParagraphStyle(textAlign = androidx.compose.ui.text.style.TextAlign.Center), displayFrom, displayTo)
                    }
                    for (line in blockLines) {
                        if (line.quoteDepth == 0 || hiddenRanges.any { it.from <= line.from && line.from < it.to }) continue
                        val start = editorDisplayOffset(line.from, replacements)
                        val end = editorDisplayOffset((line.to + 1).coerceAtMost(source.length), replacements)
                        if (start < end) {
                            val indent = (line.quoteDepth.coerceAtMost(3) * 8 + 4).sp
                            addStyle(androidx.compose.ui.text.ParagraphStyle(
                                textIndent = androidx.compose.ui.text.style.TextIndent(indent, indent)), start, end)
                        }
                    }
                    var removed = 0
                    for (item in replacements) {
                        if (tables.any { it.from == item.from && it.to == item.to } || diagrams.any { it.from == item.from && it.to == item.to }) addStyle(SpanStyle(fontSize = 28.sp), item.from - removed, item.from - removed + item.text.length)
                        removed += item.to - item.from - item.text.length
                    }
                },
                modifier = Modifier.fillMaxSize().padding(8.dp).focusRequester(editorFocus).pointerInput(buffer) {
                    var firstTap: Pair<Long, Offset>? = null
                    awaitEachGesture {
                        val down = awaitFirstDown(requireUnconsumed = false, pass = PointerEventPass.Initial)
                        var end = down
                        do {
                            val event = awaitPointerEvent(PointerEventPass.Initial)
                            end = event.changes.firstOrNull { it.id == down.id } ?: break
                        } while (end.pressed)
                        if (end.pressed || end.uptimeMillis - down.uptimeMillis > 300 || (end.position - down.position).getDistance() > viewConfiguration.touchSlop) {
                            firstTap = null
                        } else {
                            val previous = firstTap
                            if (previous != null && end.uptimeMillis - previous.first < viewConfiguration.doubleTapTimeoutMillis &&
                                (end.position - previous.second).getDistance() <= viewConfiguration.touchSlop * 2 && restoreEquationAt(end.position)) {
                                end.consume(); firstTap = null
                            } else firstTap = end.uptimeMillis to end.position
                        }
                    }
                }.pointerInput(buffer) {
                    awaitPointerEventScope {
                        while (true) {
                            val event = awaitPointerEvent(androidx.compose.ui.input.pointer.PointerEventPass.Initial)
                            val pointer = event.changes.firstOrNull { it.type == androidx.compose.ui.input.pointer.PointerType.Mouse }
                            when (event.type) {
                                androidx.compose.ui.input.pointer.PointerEventType.Move,
                                androidx.compose.ui.input.pointer.PointerEventType.Enter ->
                                    if (pointer != null) pointerDocumentation(pointer.position.takeUnless { pointer.pressed })
                                androidx.compose.ui.input.pointer.PointerEventType.Exit,
                                androidx.compose.ui.input.pointer.PointerEventType.Press -> pointerDocumentation(null)
                            }
                        }
                    }
                }.onPreviewKeyEvent { event ->
                    val key = event.nativeKeyEvent
                    val selected = buffer.state.selection
                    val hiddenTyping = hiddenRanges.any { selected.min < it.to && selected.max > it.from || selected.collapsed && selected.min in it.from until it.to }
                    val navigationMode = if (event.isCtrlPressed && !event.isAltPressed) controlArrow else if (event.isAltPressed && !event.isCtrlPressed) altArrow else "native"
                    if (event.type == KeyEventType.KeyDown && event.key == Key.Escape && symbolRequest != null) {
                        symbolRequest = null
                        true
                    } else if (event.type == KeyEventType.KeyDown && event.key == Key.I && event.isCtrlPressed &&
                        event.isAltPressed && !event.isShiftPressed && !event.isMetaPressed && showSymbolDocumentation()) {
                        true
                    } else if (event.type == KeyEventType.KeyDown && event.key == Key.Enter && event.isCtrlPressed &&
                        event.isShiftPressed && !event.isAltPressed && !event.isMetaPressed &&
                        currentCaretLink()?.let(::followCaretLink) == true) {
                        true
                    } else if (event.type == KeyEventType.KeyDown && !event.isMetaPressed && (event.key == Key.DirectionLeft || event.key == Key.DirectionRight) && navigationMode in listOf("word", "pieces") && buffer.state.composition == null) {
                        val forward = event.key == Key.DirectionRight
                        val selection = buffer.state.selection
                        val head = if (!event.isShiftPressed && !selection.collapsed) {
                            if (forward) selection.max else selection.min
                        } else simpleWordOffset(source, selection.end, forward, navigationMode == "pieces")
                        buffer.clearFolds(); buffer.clearMulti()
                        buffer.state.edit { this.selection = TextRange(if (event.isShiftPressed) selection.start else head, head) }
                        if(buffer.state.selection!=selection)buffer.advanceSourceRevision()
                        true
                    } else if (event.type == KeyEventType.KeyDown && (event.key == Key.Tab || event.key == Key.Enter) && hiddenTyping) {
                        buffer.tableSourceVisible = true; buffer.clearFolds(); true
                    } else if (event.type == KeyEventType.KeyDown && (event.isCtrlPressed || event.isMetaPressed) &&
                        !event.isAltPressed && !event.isShiftPressed && event.key == Key.I && recorded == null && buffer.openElementForm()) {
                        true
                    } else if(event.type==KeyEventType.KeyDown&&(event.isCtrlPressed||event.isMetaPressed)&&!event.isAltPressed&&buffer.state.composition==null&&(event.key==Key.Z||event.key==Key.Y)){
                        if(event.key==Key.Y||event.isShiftPressed)buffer.snippets.redoSource() else buffer.snippets.undoSource();true
                    } else if (event.type == KeyEventType.KeyDown && event.key == Key.Escape &&
                        (completionInput != null || heldPunctuation != null)) {
                        restoreHeldPunctuation()
                        completionInput = null; service?.cancelCompletion(); true
                    } else if (event.type == KeyEventType.KeyDown && activeOffers.isNotEmpty() &&
                        !event.isCtrlPressed && !event.isAltPressed && !event.isShiftPressed && !event.isMetaPressed &&
                        (event.key == Key.Enter || event.key == Key.Tab)) {
                        chooseCompletion(activeOffers[completionRow.coerceIn(activeOffers.indices)], insertAtCaret = event.key != Key.Tab)
                        true
                    } else if (submitMessage != null && event.type == KeyEventType.KeyDown &&
                        event.key == Key.Enter && !event.isShiftPressed && !event.isCtrlPressed &&
                        !event.isAltPressed && !event.isMetaPressed && buffer.state.composition == null &&
                        !composerReturnEditsDraft(buffer.text, selected.start, enterRules)) {
                        submitMessage()
                        true
                    } else if (event.type == KeyEventType.KeyDown && activeOffers.isNotEmpty() &&
                        !event.isCtrlPressed && !event.isAltPressed && !event.isShiftPressed && !event.isMetaPressed &&
                        (event.key == Key.DirectionUp || event.key == Key.DirectionDown)) {
                        completionRow = (completionRow + if (event.key == Key.DirectionDown) 1 else activeOffers.size - 1) % activeOffers.size
                        true
                    } else if (event.type == KeyEventType.KeyDown && event.isAltPressed && event.isCtrlPressed &&
                        (event.key == Key.DirectionUp || event.key == Key.DirectionDown) && moveOccurrence(event.key == Key.DirectionDown)) {
                        true
                    } else if(event.type==KeyEventType.KeyDown&&event.key==Key.Escape&&buffer.state.composition==null&&buffer.snippets.isActive){buffer.snippets.finish();true
                    } else if(event.type==KeyEventType.KeyDown&&event.key==Key.Tab&&!event.isCtrlPressed&&!event.isMetaPressed&&!event.isAltPressed&&buffer.state.composition==null&&buffer.snippets.isActive&&buffer.snippets.move(if(event.isShiftPressed)-1 else 1)){true
                    } else if (event.type == KeyEventType.KeyDown && event.key == Key.Tab && !event.isCtrlPressed && !event.isMetaPressed && !event.isAltPressed && !buffer.readOnly && buffer.state.composition == null) {
                        val selection = buffer.state.selection
                        buffer.applySourceEdits(simpleTabEdits(source, selection.min, selection.max, event.isShiftPressed), source); true
                    } else if (event.type == KeyEventType.KeyDown && event.key == Key.Spacebar && event.isCtrlPressed) {
                        if (buffer.multiRanges.size > 1 || !selection.collapsed || buffer.snippets.isActive) {
                            menu = true; scope.launch { service?.inspect() }; scope.launch { service?.complete() }
                        } else {
                            completionInput = Triple(source, selection, null)
                        }
                        true
                    } else if (buffer.multiSource == source && buffer.multiRanges.size > 1 && event.type == KeyEventType.KeyDown && !event.isCtrlPressed && !event.isMetaPressed && !event.isAltPressed && key.device?.isVirtual == false && key.unicodeChar > 0 && buffer.state.composition == null) {
                        val typed=String(Character.toChars(key.unicodeChar))
                        buffer.snippets.inputParallel(typed) || buffer.replaceMultiple(typed)
                    } else {
                        if (event.type == KeyEventType.KeyDown && !event.isCtrlPressed && !event.isMetaPressed &&
                            buffer.state.composition == null) {
                            val unicode = key.unicodeChar
                            val pairKey = when {
                                key.keyCode == android.view.KeyEvent.KEYCODE_DEL -> AndroidPairKey.Backspace
                                Character.isValidCodePoint(unicode) && !Character.isISOControl(unicode) ->
                                    AndroidPairKey.Insert(String(Character.toChars(unicode)))
                                else -> null
                            }
                            if (pairKey != null) {
                                val offered = pairInput.offer(selected, buffer.sourceRevision, pairKey)
                                scope.launch { kotlinx.coroutines.yield(); pairInput.retire(offered) }
                            }
                        }
                        false
                    }
                }.drawWithContent {
                    val layout = textLayout
                    if (layout?.layoutInput?.text?.text == display) {
                        for ((from, to) in specificationRanges) {
                            val first = layout.getLineForOffset(editorDisplayOffset(from, replacements).coerceAtMost(display.length))
                            val lastOffset = (editorDisplayOffset(to, replacements) - 1).coerceIn(0, display.length)
                            val last = layout.getLineForOffset(lastOffset)
                            val top = layout.getLineTop(first) - scroll.value
                            val bottom = layout.getLineBottom(last) - scroll.value
                            if (bottom > 0 && top < size.height && bottom > top) {
                                drawRect(specificationWarmth, Offset(0f, top), Size(size.width, bottom - top))
                            }
                        }
                    }
                    drawContent()
                    if (layout?.layoutInput?.text?.text == display && buffer.text == source && buffer.state.composition == null) {
                        drawNativeDiagnosticMarks(layout, displayDiagnostics, scroll.value.toFloat(), diagnosticError, diagnosticInfo)
                    }
                    if (layout?.layoutInput?.text?.text == display && inlayStarts != null && !composing) {
                        inlayPaint.textSize = 11.sp.toPx()
                        inlayPaint.color = inlayColor
                        for ((line, label) in inlineHints) {
                            if (line == paused) continue
                            val start = inlayStarts[line]
                            val end = nativeLanguageLineEnd(source, inlayStarts, line)
                            if (start == end || hiddenRanges.any { it.from < end && start < it.to }) continue
                            val visual = layout.getLineForOffset(editorDisplayOffset(start, replacements))
                            val last = editorDisplayOffset(end, replacements) - 1
                            if (last < 0 || layout.getLineForOffset(last) != visual) continue
                            val y = layout.getLineBaseline(visual) - scroll.value
                            val x = layout.getLineRight(visual) + 8.dp.toPx()
                            if (y >= 0 && y < size.height && x + inlayPaint.measureText(label) <= size.width) {
                                drawContext.canvas.nativeCanvas.drawText(label, x, y, inlayPaint)
                            }
                        }
                    }
                    if (layout?.layoutInput?.text?.text == display && blockLines.isNotEmpty()) {
                        val firstVisible = layout.getLineForVerticalPosition(scroll.value.toFloat())
                        val lastVisible = layout.getLineForVerticalPosition(scroll.value + size.height)
                        val visibleFrom = editorSourceOffset(layout.getLineStart(firstVisible), replacements)
                        val visibleTo = editorSourceOffset(layout.getLineEnd(lastVisible), replacements)
                        for (line in blockLines) {
                            if (line.from > visibleTo) break
                            if (line.to < visibleFrom || line.quoteDepth == 0 ||
                                hiddenRanges.any { it.from <= line.from && line.from < it.to }) continue
                            val first = layout.getLineForOffset(editorDisplayOffset(line.from, replacements))
                            val last = layout.getLineForOffset(editorDisplayOffset(line.to, replacements))
                            val top = layout.getLineTop(first) - scroll.value
                            val bottom = layout.getLineBottom(last) - scroll.value
                            if (bottom <= 0f || top >= size.height) continue
                            for (index in 0 until line.quoteDepth.coerceAtMost(3)) {
                                val x = (4 + index * 8).sp.toPx()
                                drawLine(editorOutline, Offset(x, top), Offset(x, bottom), 2.dp.toPx())
                            }
                        }
                    }
                    if (buffer.multiSource == source && layout?.layoutInput?.text?.text == display) buffer.multiRanges.drop(1).forEach { sourceRange ->
                        val range = TextRange(editorDisplayOffset(sourceRange.from, replacements), editorDisplayOffset(sourceRange.to, replacements))
                        if (range.start == range.end) { val rect = layout.getCursorRect(range.start); drawLine(color, Offset(rect.left, rect.top - scroll.value), Offset(rect.left, rect.bottom - scroll.value), 2f) }
                        else { val path = layout.getPathForRange(range.min, range.max); path.translate(Offset(0f, -scroll.value.toFloat())); drawPath(path, color.copy(alpha = .2f)) }
                    }
                }.clipToBounds().onFocusChanged { hasEditorFocus = it.isFocused }.semantics {
                    contentDescription = buffer.file.path
                    customActions = buildList {
                        if (caretLink != null) add(CustomAccessibilityAction("Open Link") { followCaretLink(caretLink) })
                        if (service != null) add(CustomAccessibilityAction("Show Symbol Documentation") { showSymbolDocumentation() })
                        if (!buffer.readOnly && service != null) add(CustomAccessibilityAction("Show completions") {
                            completionInput = Triple(source, selection, null)
                            true
                        })
                        if (occurrences.size > 1) {
                            add(CustomAccessibilityAction("Next occurrence") { moveOccurrence(true) })
                            add(CustomAccessibilityAction("Previous occurrence") { moveOccurrence(false) })
                        }
                    }
                },
                textStyle = TextStyle(fontFamily = sourceFamily, fontSize = 13.sp, lineHeight = 18.sp, color = editorPalette.foreground),
                keyboardOptions = KeyboardOptions(capitalization = KeyboardCapitalization.None, autoCorrectEnabled = false))
            }
            }
            val density = LocalDensity.current
            val layout = textLayout
            val request = symbolRequest
            val documentation = symbolText ?: if (request?.pointer == false) "Finding symbol documentation…" else null
            if (request != null && documentation != null && documentationCurrent(request) && layout?.layoutInput?.text?.text == display) {
                val caret = layout.getCursorRect(editorDisplayOffset(request.offset, replacements))
                BoxWithConstraints(Modifier.matchParentSize()) {
                    val inset = with(density) { 8.dp.toPx() }
                    val top = caret.top - scroll.value + inset
                    val bottom = caret.bottom - scroll.value + inset
                    val roomBelow = constraints.maxHeight - bottom
                    val height = minOf(with(density) { 148.dp.toPx() }, maxOf(top, roomBelow))
                    val width = minOf(maxWidth, 320.dp)
                    if (bottom > 0 && top < constraints.maxHeight && height >= with(density) { 48.dp.toPx() }) {
                        val x = (caret.left + inset).coerceIn(0f, (constraints.maxWidth - with(density) { width.toPx() }).coerceAtLeast(0f))
                        Surface(
                            modifier = Modifier.offset { IntOffset(x.toInt(), (if (roomBelow >= height) bottom else top - height).toInt()) }
                                .width(width).height(with(density) { height.toDp() }).semantics { contentDescription = "Symbol documentation" },
                            shape = MaterialTheme.shapes.small, tonalElevation = 4.dp,
                        ) {
                            Column {
                                if (!request.pointer) TextButton(onClick = { symbolRequest = null }) { Text("Close") }
                                Text(documentation, modifier = Modifier.weight(1f).verticalScroll(rememberScrollState()).padding(8.dp),
                                    fontSize = 12.sp)
                            }
                        }
                    }
                }
            } else if ((activeOffers.isNotEmpty() || callHint != null) && layout?.layoutInput?.text?.text == display) {
                val caret = layout.getCursorRect(editorDisplayOffset(selection.start, replacements))
                val offset = IntOffset(caret.left.toInt() + with(density) { 8.dp.roundToPx() },
                    caret.bottom.toInt() - scroll.value + with(density) { 8.dp.roundToPx() })
                androidx.compose.ui.window.Popup(
                    offset = offset, onDismissRequest = { completionInput = null },
                    properties = androidx.compose.ui.window.PopupProperties(focusable = false),
                ) {
                    NativeCaretCompletionRows(activeOffers, completionRow, callHint, service) { chooseCompletion(it) }
                }
            }
            // Values were evaluated in this stopped frame. Keep them out of
            // the program bytes and use the layout's actual end-of-line caret.
            if (paused != null && debug != null && layout?.layoutInput?.text?.text == display) {
                val start = debugLineOffset(source, paused)
                if (start != null) {
                    val end = source.indexOf('\n', start).let { if (it < 0) source.length else it }
                    val rect = layout.getCursorRect(editorDisplayOffset(end, replacements))
                    val values = debug.watches.mapNotNull { expression -> debug.values[expression]?.let { "$expression = $it" } }.joinToString("  ")
                    if (values.isNotEmpty()) Text(values.take(240), color = MaterialTheme.colorScheme.onSurfaceVariant.copy(alpha = .65f), fontSize = 11.sp, fontFamily = FontFamily.Monospace, maxLines = 1,
                        modifier = Modifier.offset { IntOffset(rect.right.toInt() + 12, rect.top.toInt() - scroll.value + with(density) { 8.dp.roundToPx() }) }.semantics { contentDescription = "Watched expressions at evaluation line" })
                }
            }
            val previewLayout = layout?.takeIf { it.layoutInput.text.text == display }
            tables.forEachIndexed { index, table ->
                val replacement = replacements.firstOrNull { it.from == table.from && it.to == table.to } ?: return@forEachIndexed
                key(index) {
                    val bounds = retainPreviewBounds(previewLayout?.previewBounds(
                        editorDisplayOffset(table.from, replacements), replacement.text.length))
                    if (bounds != null) InlineTableGrid(table, source, buffer, Modifier
                        .offset { IntOffset(0, bounds.first.toInt() - scroll.value + 8.dp.roundToPx()) }
                        .padding(horizontal = 8.dp).fillMaxWidth().height(with(density) { bounds.second.toDp() }))
                }
            }
            if (layout?.layoutInput?.text?.text == display) outputs.forEach { (line, output) ->
                val start = debugLineOffset(source, line) ?: return@forEach
                val end = source.indexOf('\n', start).let { if (it < 0) source.length else it }
                val top = layout.getLineBottom(layout.getLineForOffset(editorDisplayOffset(end, replacements))) - scroll.value
                NativeInlineTerminal(output, Modifier.offset { IntOffset(0, top.toInt() + with(density) { 8.dp.roundToPx() }) }
                    .padding(horizontal = 8.dp).fillMaxWidth().height(180.dp))
            }
            previews.groupBy { it.line }.values.forEach { group ->
                key(group.map { equationKeys.getValue(it.from) }) {
                    val end = source.indexOf('\n', group.maxOf { it.renderedTo }).let { if (it < 0) source.length else it }
                    val anchor = editorDisplayOffset(end, replacements)
                    val top = retainPreviewBounds(previewLayout?.let { it.getLineBottom(it.getLineForOffset(anchor)) })
                    if (top != null) Row(Modifier.offset { IntOffset(0, top.toInt() - scroll.value + 8.dp.roundToPx()) }.padding(horizontal = 8.dp).fillMaxWidth().height(80.dp)) {
                        group.forEach { equation ->
                            key(equationKeys.getValue(equation.from)) {
                                Box(Modifier.weight(1f).fillMaxHeight()) {
                                    val key = equationKeys.getValue(equation.from)
                                    DisposableEffect(key) { onDispose { readyMath.remove(key) } }
                                    NativeMathView(equation.body, Modifier.fillMaxSize(), onReady = {
                                        readyMath[key] = true
                                    })
                                    Box(Modifier.fillMaxSize().pointerInput(buffer, equation, source) {
                                        detectTapGestures(onDoubleTap = {
                                            if (buffer.text == source && buffer.inlineMarkup.source == source && buffer.state.composition == null) {
                                                val body = equation.body.trim()
                                                val leading = equation.body.length - equation.body.trimStart().length
                                                val fraction = (it.x / size.width.coerceAtLeast(1)).coerceIn(0f, 1f)
                                                val position = java.text.BreakIterator.getCharacterInstance().apply { setText(body) }
                                                val raw = (fraction * body.length).toInt()
                                                val offset = if (position.isBoundary(raw)) raw else position.following(raw)
                                                buffer.exposedEquation = equation.from
                                                val caret = equation.from + leading + offset
                                                buffer.state.edit { this.selection = TextRange(caret) }
                                                editorFocus.requestFocus()
                                            }
                                        })
                                    }.semantics {
                                        contentDescription = "Rendered equation"
                                        onClick(label = "Edit equation source") {
                                            if (buffer.text != source || buffer.inlineMarkup.source != source) false
                                            else { buffer.exposedEquation = equation.from; true }
                                        }
                                    })
                                }
                            }
                        }
                    }
                }
            }
            diagrams.forEachIndexed { index, diagram ->
                val replacement = replacements.firstOrNull { it.from == diagram.from && it.to == diagram.to } ?: return@forEachIndexed
                key(index, diagram.renderer, diagram.body) {
                    val bounds = retainPreviewBounds(previewLayout?.previewBounds(
                        editorDisplayOffset(diagram.from, replacements), replacement.text.length))
                    if (bounds != null) {
                        val (top, height) = bounds
                        if (diagram.renderer == "terminal") NativeInlineTerminal(diagram.body, Modifier.offset { IntOffset(0, top.toInt() - scroll.value + 8.dp.roundToPx()) }.padding(horizontal = 8.dp).fillMaxWidth().height(with(density) { height.toDp() }), editSource = { if (buffer.text == source && buffer.inlineMarkup.source == source) buffer.sourceTable = diagram.from })
                        else Column(Modifier.offset { IntOffset(0, top.toInt() - scroll.value + 8.dp.roundToPx()) }.padding(horizontal = 8.dp).fillMaxWidth().height(with(density) { height.toDp() }).background(MaterialTheme.colorScheme.surface)) {
                            OutlinedButton(onClick = { if (buffer.text == source && buffer.inlineMarkup.source == source) buffer.sourceTable = diagram.from }) { Text("Edit source text", fontSize = 12.sp) }
                            val follow: (String) -> Unit = { href ->
                                if (buffer.text == source && buffer.inlineMarkup.source == source) buffer.followWorkspaceLink?.invoke(href)
                            }
                            if (diagram.renderer == "code-model") {
                                var refresh by remember(buffer) { mutableStateOf(0) }
                                val path = buffer.file.path
                                val architecture by produceState<Pair<String?, String>>(null to "Reading the code model…", buffer, path, refresh, diagram.body) {
                                    var revision: String? = null
                                    value = null to "Reading the code model…"
                                    do {
                                        try {
                                            val engine = buffer.receiptEngine ?: error("Reconnect to the workspace and refresh.")
                                            val body = org.json.JSONObject().put("uri", languageURI(path))
                                                .put("script", diagram.body).put("revision", revision)
                                            val result = engine.request("POST", "/api/diagram/model", body)
                                            if (buffer.file.path != path) return@produceState
                                            val scene = result.optJSONObject("scene")
                                            if (scene != null) {
                                                revision = result.getString("revision")
                                                value = scene.toString() to ""
                                            }
                                        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
                                        catch (failure: Exception) {
                                            revision = null
                                            value = null to (failure.message ?: "Architecture unavailable.")
                                        }
                                        kotlinx.coroutines.delay(2500)
                                    } while (buffer.file.path == path)
                                }
                                Box(Modifier.fillMaxWidth().weight(1f)) {
                                    val scene = architecture.first
                                    if (scene == null) Text(architecture.second)
                                    else NativeMathView(scene, Modifier.fillMaxSize(), diagramRenderer = "graph", onLink = follow)
                                    TextButton(onClick = { refresh++ }, modifier = Modifier.align(Alignment.TopEnd)) { Text("↻", Modifier.semantics { contentDescription = "Refresh diagram" }) }
                                }
                            } else NativeMathView(diagram.body, Modifier.fillMaxWidth().weight(1f), diagramRenderer = diagram.renderer, onLink = follow)
                        }
                    }
                }
            }
            if (inline.diagrams.any { it.from == buffer.sourceTable }) OutlinedButton(onClick = { buffer.sourceTable = null }) { Text(if (inline.diagrams.firstOrNull { it.from == buffer.sourceTable }?.renderer == "terminal") "Render terminal" else "Render diagram", fontSize = 12.sp) }
            if ((buffer.tableSourceVisible || buffer.sourceTable != null) && inlineTables(inline).isNotEmpty()) OutlinedButton(onClick = { buffer.sourceTable = null; buffer.tableSourceVisible = false }) { Text("Edit tables as grids", fontSize = 12.sp) }
            }
            Canvas(Modifier.width(40.dp).fillMaxHeight().semantics {
                contentDescription = "Document minimap"
                if (landmarks.isNotEmpty()) stateDescription = "${landmarks.size} symbol landmarks"
                progressBarRangeInfo = ProgressBarRangeInfo(if (scroll.maxValue > 0) scroll.value.toFloat() / scroll.maxValue else 0f, 0f..1f)
                setProgress { fraction -> buffer.clearFolds(); scope.launch { scroll.scrollTo((fraction.coerceIn(0f, 1f) * scroll.maxValue).toInt()) }; true }
            }.pointerInput(scroll) { detectTapGestures { point ->
                buffer.clearFolds()
                scope.launch { scroll.scrollTo((point.y / size.height.coerceAtLeast(1) * scroll.maxValue).toInt().coerceIn(0, scroll.maxValue)) }
            } }) {
                val lines = source.lineSequence().toList()
                val rows = minOf(lines.size, maxOf(1, (size.height / 2).toInt()))
                repeat(rows) { row ->
                    drawLine(color.copy(alpha = .5f), Offset(2f, row * size.height / rows), Offset(minOf(size.width - 2, 2 + lines[row * lines.size / rows].length * 1.3f), row * size.height / rows))
                }
                val total = scroll.maxValue.toFloat() + scroll.viewportSize
                if (total > 0) drawRect(color.copy(alpha = .15f), Offset(0f, scroll.value / total * size.height), Size(size.width, maxOf(4f, scroll.viewportSize / total * size.height)))
                for (passage in specificationPassages) {
                    val width = when (passage.status) { "uncovered" -> 6.dp; "unknown" -> 4.dp; else -> 2.dp }.toPx()
                    val top = passage.first * size.height / lines.size
                    val height = ((passage.last - passage.first + 1) * size.height / lines.size).coerceIn(2.dp.toPx(), 8.dp.toPx())
                    drawRect(specificationMark, Offset(size.width - width, top), Size(width, height))
                }
                val landmarkHeight = 3.dp.toPx().coerceAtMost(size.height)
                for (symbol in landmarks) {
                    val y = (symbol.line * size.height / lines.size).coerceAtMost(size.height - landmarkHeight)
                    drawRect(color, Offset(size.width - 11.dp.toPx(), y), Size(4.dp.toPx(), landmarkHeight))
                }
            }
            if (debug != null) NativeDebugRail(buffer, debug, textLayout, scroll, replacements, recorded, reviewPatch, recordedRun, recordedConstruction, patchCommentEngine, showRunTerminal, buildWorkspace)
            else if (buffer.startupObservation) Spacer(Modifier.width(30.dp))
        }
        Box(Modifier.align(androidx.compose.ui.Alignment.TopEnd).padding(end = if (debug != null || buffer.startupObservation) 66.dp else 42.dp)) {
            Text("⌁", modifier = Modifier.background(MaterialTheme.colorScheme.surface).clickable {
                menu = true; scope.launch { service?.inspect() }; scope.launch { service?.complete() }
            }.padding(4.dp).semantics { contentDescription = "Language tools" })
            DropdownMenu(expanded = menu, onDismissRequest = { menu = false;service?.cancelCompletion() }) {
                if (service != null) DropdownMenuItem(text = { Text("Show Symbol Documentation") }, onClick = {
                    menu = false
                    showSymbolDocumentation()
                })
                if (service != null) OutlinedTextField(service.symbolQuery, { service.symbolQuery = it }, label = { Text("Symbol search") }, singleLine = true)
                for (query in SemanticQuery.entries) DropdownMenuItem(text = { Text(query.label) }, onClick = { scope.launch { service?.navigate(query) } })
                Text("Editor settings", modifier = Modifier.padding(8.dp))
                DropdownMenuItem(text = { Text((if (showInlayHints) "✓ " else "") + "Show inlay hints") }, onClick = {
                    editorPreferences.edit().putBoolean("inlayHints", !showInlayHints).apply()
                })
                Text("Enter indentation", modifier = Modifier.padding(horizontal = 8.dp), fontSize = 12.sp)
                for ((value, title) in listOf("smart" to "Smart (language rules)", "copy" to "Match current line", "none" to "None")) {
                    DropdownMenuItem(text = { Text((if (enterIndent == value) "✓ " else "") + title) }, onClick = { editorPreferences.edit().putString("enterIndent", value).apply() })
                }
                for ((label, key, current) in listOf(Triple("Ctrl + Left/Right", "controlArrow", controlArrow), Triple("Alt + Left/Right", "altArrow", altArrow))) {
                    Text(label, modifier = Modifier.padding(horizontal = 8.dp), fontSize = 12.sp)
                    for ((value, title) in listOf("native" to "Platform default", "word" to "Whole identifier", "pieces" to "Word pieces")) {
                        DropdownMenuItem(text = { Text((if (current == value) "✓ " else "") + title) }, onClick = {
                            editorPreferences.edit().putString(key, value).apply()
                        })
                    }
                }
                HorizontalDivider()
                Column(Modifier.width(320.dp).heightIn(max = 460.dp).verticalScroll(rememberScrollState()).padding(8.dp)) {
                    Text("Language tools", fontSize = 14.sp)
                    if(buffer.snippets.isActive){
                        TextButton(onClick={buffer.snippets.move(1)}){Text("Next template field")}
                        TextButton(onClick={buffer.snippets.move(-1)}){Text("Previous template field")}
                        buffer.snippets.choices.forEach{choice->TextButton(onClick={buffer.snippets.choose(choice)}){Text(choice.ifEmpty{"Empty value"})}}
                        TextButton(onClick={buffer.snippets.finish()}){Text("Finish template editing")}
                    }
                    Text(service?.completionNotice?.takeIf{it.isNotEmpty()} ?: buffer.snippets.notice.takeIf{it.isNotEmpty()} ?: service?.status ?: "Language services not connected. Reconnect the workspace.", fontSize = 11.sp)
                    if (service != null) {
                        Text("Last received information; refresh for current position.", fontSize = 11.sp)
                        if (service.hover.isNotEmpty()) Text(service.hover, fontSize = 12.sp)
                        if (service.signature.isNotEmpty()) Text(service.signature, fontFamily = FontFamily.Monospace, fontSize = 12.sp)
                        service.inlays.take(50).forEach { Text(it, fontSize = 11.sp) }
                    }
                    if (service != null) service.diagnostics.forEach { item ->
                        if (item.from != null && item.to != null) WithDisabledReason(if (service.diagnosticSource != source) "Refresh diagnostics against the current source." else null) { available -> TextButton(enabled = available, onClick = { buffer.selectSourceRange(item.from, item.to, service.diagnosticSource) }) { Text(item.message) } }
                        else Text(item.message + " (server message; source version unavailable)", fontSize = 12.sp)
                    }
                    if (!service?.locationStatus.isNullOrEmpty()) Text(service?.locationStatus.orEmpty(), fontSize = 12.sp)
                    service?.currentDependencyReading?.let { reading ->
                        Text(reading.title, fontSize = 14.sp)
                        androidx.compose.runtime.key(reading) {
                            val list = rememberLazyListState(initialFirstVisibleItemIndex = maxOf(0, (reading.definitionLine ?: 0) - 2))
                            androidx.compose.foundation.text.selection.SelectionContainer {
                                LazyColumn(Modifier.fillMaxWidth().heightIn(max = 224.dp), state = list) {
                                    itemsIndexed(reading.lines) { index, line ->
                                        val definition = index == reading.definitionLine
                                        Text(line.ifEmpty { " " }, Modifier.fillMaxWidth().then(
                                            if (definition) Modifier.background(MaterialTheme.colorScheme.secondaryContainer) else Modifier
                                        ), fontFamily = FontFamily.Monospace, fontSize = 12.sp,
                                            fontWeight = if (definition) FontWeight.Bold else FontWeight.Normal)
                                    }
                                }
                            }
                        }
                    }
                    service?.locations?.forEach { location ->
                        WithDisabledReason(if (location.path == null) "The provider gave no path for this location." else if (source != service.locationSource) "Refresh the location against the current source." else if (buffer.state.selection != service.locationSelection) "Request a new location from the current selection." else null) { available -> TextButton(enabled = available, onClick = { if (service.open(location)) menu = false }) { Text(location.label) } }
                    }
                    service?.suggestions?.forEach { item ->
                        WithDisabledReason(if (!(service.canAcceptCompletion(item))) "Request a new completion from the current source and selection." else null) { available -> TextButton(enabled = available, onClick = { scope.launch {if (service.accept(item)) menu = false} }) {
                            Column { Text(item.displayLabel, fontFamily = FontFamily.Monospace, color = LocalIDEEditorPalette.current.token(item.kindRole)); Text(item.displayDetail, fontSize = 11.sp) }
                        } }
                    }
                    TextButton(onClick = { scope.launch { service?.inspect() }; scope.launch { service?.complete() } }) { Text("Refresh language tools") }
                    TextButton(onClick = { service?.start() }) { Text("Retry language services") }
                }
            }
        }
        if (buffer.showMulti) AlertDialog(onDismissRequest = { buffer.showMulti = false }, title = { Text("Edit selections") }, text = {
            OutlinedTextField(buffer.multiText, { buffer.multiText = it }, label = { Text("Insert at selections") })
        }, confirmButton = { WithDisabledReason(if (buffer.readOnly) "This source is read-only." else null) { available -> TextButton(enabled = available, onClick = { if(!buffer.snippets.inputParallel(buffer.multiText))buffer.replaceMultiple(buffer.multiText); buffer.showMulti = false; buffer.focusSource?.invoke() }) { Text("Apply to selections") } } }, dismissButton = { TextButton(onClick = { buffer.showMulti = false }) { Text("Cancel") } })
        if (recorded == null && buffer.canAuthorElements) NativeElementForm(buffer)
        if (buffer.showFind) NativeFindPanel(buffer, Modifier.simpleReveal().align(Alignment.TopEnd).padding(4.dp).widthIn(max = 360.dp).fillMaxWidth())
    }
}
</ui:copy>

Compose text state is owned by the document buffer rather than remembered inside a tab. File folders expand in place. A failed save is visible in its document while the original text remains editable.

## Read full filenames inside the split

Manifest rows can open package inspection in a floating menu. Fetch the
workspace-scoped reading when the menu opens, and keep the package search
and target filter in place while following dependencies and their callers.

Give file labels the measured pane width so they wrap on a narrow phone.
Scroll vertically through the resulting rows. Preserve the path as the
row key and use the same file-opening action when any line of a label is tapped.
The View command gives a standalone Files pane zero space. The split still
composes both children, so the neighboring editor keeps its native state.

Place the status row after the scrolling tree or weighted editor. The row
belongs to the active tab, so it stays at that pane’s edge when the layout
splits or the user focuses another editor. Long labels yield to retry controls.

Load recorded authorship independently of Compose text input. The status bar can stack its counts in a narrow pane. The output transformation fades a recorded agent range after projection into display coordinates, while preserving the syntax token colors.

Document status displays directional specification metrics in a floating
Android menu. The selected metric identifies behaviors and requirements.
The reader can follow graph relationships or open a saved passage. The
touch navigation rechecks its evidence while the underlying editor retains
ownership of text and drafts.

Specification coverage refreshes the saved baseline independently of the
floating inspector. It keeps the metric and matching-passage position in the
workspace. The editor checks the path and saved bytes before drawing cues.
The tree counts distinct entries across a folder and its descendants even
while the focused editor holds a draft. Line inspection uses the existing
overflow rail and exposes the status as text. A hidden literate owner can be opened through its exact
indexed document address after the confined source read confirms the mounted
workspace. The subsequent reveal verifies its passage in the document.
Large consequence lists have a disclosure. Place the review button before
the rationale fields so a mobile keyboard leaves the action reachable, and
dismiss the keyboard after submission.

Files rows and file tabs use the same leading glyph. Either label opens the
file popup with a secondary click or touch long press. A tab keeps its own close action. The popup knows
which file supplied it, so another selected editor cannot redirect a rename
or delete.

<ui:copy id="simple-0d1e071614-1">
@Composable internal fun PaneStatusBar(content: @Composable RowScope.() -> Unit = {}) {
    Box(Modifier.fillMaxWidth().heightIn(min = 26.dp).background(MaterialTheme.colorScheme.surfaceContainer)) {
        Row(Modifier.fillMaxWidth().heightIn(min = 26.dp).padding(horizontal = 8.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically,
            content = content)
        HorizontalDivider(Modifier.align(Alignment.TopCenter))
    }
}

@Composable internal fun PaneStatusText(label: String, modifier: Modifier = Modifier) {
    Text(label, modifier, fontSize = 11.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
}

@Composable internal fun PaneStatusAction(label: String, description: String, action: () -> Unit) {
    PaneStatusText(label, Modifier.heightIn(min = 26.dp).wrapContentHeight()
        .clickable(role = Role.Button, onClick = action).semantics { contentDescription = description })
}

internal fun editorPosition(buffer: DocumentBuffer): String {
    val caret = buffer.sourceSelection.end
    buffer.sourcePosition?.invoke(caret)?.let { (line, column) ->
        return "Ln ${line + 1}, Col ${column + 1}"
    }
    val position = languagePosition(buffer.text, caret)
    return "Ln ${position.getInt("line") + 1}, Col ${position.getInt("character") + 1}"
}

internal fun editorSaveState(buffer: DocumentBuffer): String = when {
    buffer.resourceDeleted -> "Deleted source"
    buffer.readOnly -> "Read-only"
    buffer.liveSourceStatus != null -> checkNotNull(buffer.liveSourceStatus)
    buffer.saving -> "Saving…"
    buffer.dirty -> "Modified"
    else -> "Saved"
}

private inline fun List<IntRange>.partitionPoint(before: (IntRange) -> Boolean): Int {
    var lower = 0
    var upper = size
    while (lower < upper) {
        val middle = (lower + upper) ushr 1
        if (before(this[middle])) lower = middle + 1 else upper = middle
    }
    return lower
}

@Composable private fun RecordedAuthorshipLegend(buffer: DocumentBuffer) {
    val reading = buffer.currentAuthorship
    val total = reading?.total ?: remember(buffer.sourceRevision) { buffer.text.count { it == '\n' } + 1 }
    val human = "${reading?.human ?: 0}/$total human"
    val agent = "${reading?.agent ?: 0}/$total AI"
    Column(Modifier.clearAndSetSemantics {
        contentDescription = human + " authored lines, " + agent + " authored lines"
    }, verticalArrangement = Arrangement.Center) {
        PaneStatusText(human)
        Text(agent, color = androidx.compose.material3.LocalContentColor.current.copy(alpha = recordedAgentOpacity),
            fontSize = 11.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

internal data class CoveragePassage(
    val path: String, val first: Int, val last: Int, val hash: String, val prompt: RecordedPrompt?,
) {
    fun matches(source: String): Boolean {
        if (prompt != null) return prompt.matches(source)
        val lines = Regex("[^\n]*\n|[^\n]+$").findAll(source).drop(first - 1).take(last - first + 1).toList()
        return lines.size == last - first + 1 && debugHash(lines.joinToString("") { it.value }) == hash
    }
}

private data class SpecificationCoverageNode(
    val id: String, val title: String, val kind: String, val passage: CoveragePassage?, val anchorState: String,
)

private data class SpecificationCoverageEdge(
    val from: String, val to: String, val relationship: String, val claim: String, val reason: String, val anchorState: String,
)

private data class SpecificationCoverageMetric(
    val covered: List<String>, val uncovered: List<String>, val unknown: List<String>,
) {
    val rows get() = uncovered.map { it to "uncovered" } + unknown.map { it to "unknown" } + covered.map { it to "covered" }

    fun title(name: String, includeUnknown: Boolean = false): String {
        val total = covered.size + uncovered.size + if (includeUnknown) unknown.size else 0
        val ratio = "$name ${covered.size}/$total"
        return if (unknown.isEmpty()) ratio else "$ratio · ${unknown.size} unknown"
    }
}

private data class CoverageDecision(
    val id: String, val status: String, val fingerprint: String, val head: String?,
    val eligible: Boolean, val anchorCurrent: Boolean, val affected: List<String>,
    val impact: Int, val evidenceRisk: Boolean, val history: List<org.json.JSONObject>,
) {
    val label get() = status.replace('-', ' ')
}

internal enum class CoverageMetricChoice(val title: String) {
    Requirements("Requirements"), Specification("Specification"), Review("Human review"),
    Verification("Verification"), Provenance("Provenance")
}

internal data class SpecificationPassageKey(val entry: String, val path: String, val first: Int, val last: Int)

internal data class ProjectedSpecificationPassage(
    val key: SpecificationPassageKey, val anchor: CoveragePassage, val status: String,
) {
    val first get() = anchor.first - 1
    val last get() = anchor.last - 1
}

internal data class SpecificationCues(val path: String, val baseline: String, val passages: List<ProjectedSpecificationPassage>)
internal data class SpecificationTree(val mount: java.util.UUID, val metric: CoverageMetricChoice, val counts: Map<String, Int>)
internal data class SpecificationInspectionRequest(val entry: String, val revision: Long, val id: java.util.UUID = java.util.UUID.randomUUID())

private data class SpecificationProjection(val passages: List<ProjectedSpecificationPassage>, val counts: Map<String, Int>)


private data class SpecificationCoverageReading(
    val requirements: SpecificationCoverageMetric, val specification: SpecificationCoverageMetric,
    val humanReview: SpecificationCoverageMetric?, val decisions: List<CoverageDecision>,
    val verification: SpecificationCoverageMetric?, val provenance: SpecificationCoverageMetric?,
    val verificationEvidence: Map<String, org.json.JSONObject>, val provenanceEvidence: Map<String, org.json.JSONObject>,
    val nodes: Map<String, SpecificationCoverageNode>, val edges: List<SpecificationCoverageEdge>,
    val sources: Set<String>,
) {
    fun metric(choice: CoverageMetricChoice) = when (choice) {
        CoverageMetricChoice.Requirements -> requirements
        CoverageMetricChoice.Specification -> specification
        CoverageMetricChoice.Review -> humanReview
        CoverageMetricChoice.Verification -> verification
        CoverageMetricChoice.Provenance -> provenance
    }

    fun project(choice: CoverageMetricChoice): SpecificationProjection {
        val passages = mutableListOf<ProjectedSpecificationPassage>()
        val counts = mutableMapOf<String, Int>()
        val links = edges.filter {
            it.claim == "explicit" || (it.claim == "derived" && it.relationship == "derives-from")
        }.groupBy { if (it.relationship == "specifies") it.from else it.to }
        val scopes = decisions.associateBy { it.id }
        for ((entry, status) in metric(choice)?.rows.orEmpty()) {
            val visited = mutableSetOf<String>()
            val locations = mutableSetOf<SpecificationPassageKey>()
            val paths = mutableSetOf<String>()
            val pending = ArrayDeque<String>()
            if (choice == CoverageMetricChoice.Review) pending.addAll(scopes[entry]?.affected.orEmpty())
            pending.add(entry)
            while (pending.isNotEmpty()) {
                val id = pending.removeFirst()
                if (!visited.add(id)) continue
                val node = nodes[id] ?: continue
                val anchor = node.passage
                if (node.anchorState == "current" && anchor != null && anchor.prompt == null && anchor.path in sources) {
                    val key = SpecificationPassageKey(entry, anchor.path, anchor.first, anchor.last)
                    if (locations.add(key)) passages.add(ProjectedSpecificationPassage(key, anchor, status))
                    val segments = anchor.path.split('/')
                    for (depth in 1..segments.size) paths.add(segments.take(depth).joinToString("/"))
                }
                for (edge in links[id].orEmpty()) {
                    if (edge.anchorState != "current" && !(status == "unknown" && edge.claim == "explicit")) continue
                    when (edge.relationship) {
                        "specifies" -> if (node.kind == "requirement") pending.add(edge.to)
                        "implements" -> pending.add(edge.from)
                        "verifies" -> if (choice == CoverageMetricChoice.Verification) pending.add(edge.from)
                        "derives-from" -> if (node.kind == "implementation" && nodes[edge.from]?.kind == "implementation") pending.add(edge.from)
                    }
                }
            }
            for (path in paths) counts[path] = (counts[path] ?: 0) + 1
        }
        return SpecificationProjection(passages, counts)
    }
}

private fun specificationCoverage(raw: org.json.JSONObject): SpecificationCoverageReading? {
    if (raw.getString("state") == "undeclared") return null
    fun metric(key: String): SpecificationCoverageMetric {
        val value = raw.getJSONObject(key)
        fun ids(bucket: String): List<String> {
            val array = value.getJSONArray(bucket)
            return List(array.length(), array::getString)
        }
        return SpecificationCoverageMetric(ids("covered"), ids("uncovered"), ids("unknown"))
    }
    fun passage(value: org.json.JSONObject): CoveragePassage? = when (value.getString("type")) {
        "prompt" -> promptRef(value, "prompt")?.let { CoveragePassage(it.session, it.line, it.line, "", it) }
        "passage" -> {
            val lines = value.getJSONArray("lines")
            val first = lines.getInt(0)
            val last = lines.getInt(1)
            if (first < 1 || last < first) null
            else CoveragePassage(value.getString("path"), first, last, value.getString("sha256"), null)
        }
        else -> null
    }

    val nodeArray = raw.getJSONArray("nodes")
    val nodes = List(nodeArray.length()) { index ->
        val item = nodeArray.getJSONObject(index)
        val node = item.getJSONObject("node")
        SpecificationCoverageNode(node.getString("id"), node.getString("title"), node.getString("kind"),
            node.optJSONObject("anchor")?.let(::passage), item.getString("anchor_state"))
    }.associateBy { it.id }
    val edgeArray = raw.getJSONArray("edges")
    val edges = List(edgeArray.length()) { index ->
        val item = edgeArray.getJSONObject(index)
        val edge = item.getJSONObject("edge")
        SpecificationCoverageEdge(edge.getString("from"), edge.getString("to"), edge.getString("relationship"),
            edge.getString("claim"), edge.getString("reason"), item.getString("anchor_state"))
    }
    val decisions = raw.optJSONArray("decisions")?.let { rows ->
        List(rows.length()) { index ->
            val decision = rows.getJSONObject(index)
            val artifacts = decision.getJSONArray("affected")
            val history = decision.getJSONArray("history")
            CoverageDecision(decision.getString("id"), decision.getString("status"), decision.getString("fingerprint"),
                if (decision.isNull("head")) null else decision.getString("head"),
                decision.getBoolean("eligible"), decision.getBoolean("anchor_current"),
                List(artifacts.length(), artifacts::getString), decision.getInt("impact"),
                decision.getBoolean("evidence_risk"), List(history.length(), history::getJSONObject))
        }
    }.orEmpty()
    fun evidence(key: String): Map<String, org.json.JSONObject> {
        val rows = raw.optJSONArray(key) ?: return emptyMap()
        return List(rows.length(), rows::getJSONObject).associateBy { it.getString("target") }
    }
    return SpecificationCoverageReading(metric("requirements"), metric("specification"),
        if (raw.optJSONObject("human_review") != null) metric("human_review") else null, decisions,
        if (raw.optJSONObject("verification") != null) metric("verification") else null,
        if (raw.optJSONObject("provenance") != null) metric("provenance") else null,
        evidence("verification_evidence"), evidence("provenance_evidence"), nodes, edges,
        raw.optJSONObject("passage_sources")?.keys()?.asSequence()?.toSet().orEmpty())
}

@Composable private fun SpecificationCoverageInspection(workspace: Workspace, buffer: DocumentBuffer, tab: String) {
    val server = workspace.engine
    val path = buffer.file.path
    val revision = buffer.sourceRevision
    val baseline = buffer.base
    val mount = workspace.sourceNavigationEpoch
    val observed = !buffer.startupObservation && !buffer.isUntitledDraft && !buffer.resourceDeleted
    val ready = server != null && observed && !buffer.dirty
    var showing by remember(buffer, server, path, revision, mount) { mutableStateOf(false) }
    var owner by remember { mutableIntStateOf(0) }
    var reading by remember(buffer, server, path, baseline, mount) { mutableStateOf<SpecificationCoverageReading?>(null) }
    var notice by remember(buffer, server, path, baseline, mount) { mutableStateOf("") }
    val metricChoice = workspace.specificationMeasure
    var selected by remember(buffer, path, mount) { mutableStateOf<String?>(null) }
    var page by remember { mutableIntStateOf(0) }
    val refresh = remember(buffer, path, mount) { kotlinx.coroutines.channels.Channel<Unit>(kotlinx.coroutines.channels.Channel.CONFLATED) }

    fun live() = workspace.engine === server && workspace.sourceNavigationEpoch == mount &&
        workspace.bufferForTab(tab) === buffer && buffer.base == baseline && buffer.file.path == path && !buffer.resourceDeleted

    fun active(intent: Int) = showing && owner == intent && live() && buffer.sourceRevision == revision && !buffer.dirty

    fun inspect(entry: String? = null) {
        if (!ready || !live()) return
        owner++
        page = 0
        selected = entry
        showing = true
    }

    LaunchedEffect(buffer.specificationInspection) {
        val request = buffer.specificationInspection ?: return@LaunchedEffect
        buffer.specificationInspection = null
        if (request.revision == revision) inspect(request.entry)
    }

    LaunchedEffect(observed, buffer, server, path, baseline, mount) {
        if (!observed || server == null || !live()) return@LaunchedEffect
        notice = "Reading coverage…"
        val hash = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { debugHash(baseline) }
        val address = "/api/specification-coverage?path=" + java.net.URLEncoder.encode(path, "UTF-8")
        var freshness: String? = null
        while (live()) {
            try {
                val query = freshness?.let { address + "&since=" + java.net.URLEncoder.encode(it, "UTF-8") } ?: address
                val response = server.request("GET", query)
                check(response.getString("path") == path && response.getString("source_sha256") == hash) {
                    "Coverage is unavailable for this source revision."
                }
                if (response.getString("state") != "unchanged") {
                    val parsed = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
                        specificationCoverage(response)
                    }
                    if (!live()) return@LaunchedEffect
                    reading = parsed
                    freshness = response.optString("freshness_token").takeIf { !response.isNull("freshness_token") }
                    notice = if (parsed == null) "This workspace has no coverage declaration." else ""
                }
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                if (!live()) return@LaunchedEffect
                reading = null
                notice = error.message ?: "Coverage is unavailable."
                freshness = null
            }
            if (kotlinx.coroutines.withTimeoutOrNull(1500) { refresh.receive() } != null) freshness = null
        }
    }

    var projection by remember(buffer, path, baseline, mount, metricChoice) { mutableStateOf<SpecificationProjection?>(null) }
    LaunchedEffect(reading, metricChoice, path, baseline, mount) {
        val graph = reading
        val result = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { graph?.project(metricChoice) }
        if (!live() || reading !== graph || workspace.specificationMeasure != metricChoice) return@LaunchedEffect
        projection = result
        buffer.specificationCues = result?.let { reading ->
            SpecificationCues(path, baseline, reading.passages.filter { it.key.path == path })
        }
        workspace.specificationTree = result?.let { SpecificationTree(mount, metricChoice, it.counts) }
    }

    fun openAt(passage: CoveragePassage, visit: SpecificationPassageKey?) {
        val intent = owner
        val observedGraph = reading
        workspace.viewModelScope.launch {
            fun current() = active(intent) && reading === observedGraph
            if (!current()) return@launch
            try {
                val folder = passage.path.substringBeforeLast('/', "")
                var file = workspace.workspaceFolder(folder)?.firstOrNull { it.path == passage.path && !it.dir }
                if (file == null && passage.prompt == null && server != null) {
                    val root = server.sourceRootAddress
                    val id = server.sourceWorkspaceID
                    val observed = server.startupSource(passage.path)
                    if (!current()) return@launch
                    if (id != null && root != null && observed.workspaceID == id && observed.rootPath == root &&
                        observed.path == passage.path && server.sourceRootAddress == root && server.sourceWorkspaceID == id &&
                        observed.docID != null) {
                        file = FileNode(passage.path.substringAfterLast('/'), passage.path, false, emptyList(), observed.docID, null)
                    }
                }
                val target = workspace.loadBuffer(file ?: error("The evidence file is unavailable in this workspace."))
                val source = target.text
                val matches = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { passage.matches(source) }
                if (!current()) return@launch
                check(matches && target.text == source) { "The evidence passage changed. Reopen coverage to refresh it." }
                workspace.openSemanticLocation(SemanticLocation(languageURI(passage.path), passage.first - 1, 0),
                    expectedSource = source, isCurrent = ::current, onRevealed = {
                        if (visit != null) workspace.specificationVisit = visit
                        showing = false
                    })
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                if (active(intent)) notice = error.message ?: "The evidence passage is unavailable."
            }
        }
    }

    fun open(passage: CoveragePassage) = openAt(passage, null)

    fun navigate(direction: Int) {
        val passages = projection?.passages.orEmpty()
        if (passages.isEmpty()) return
        val found = passages.indexOfFirst { it.key == workspace.specificationVisit }
        val start = if (found >= 0 || direction == 1) found else 0
        val target = passages[(start + direction + passages.size) % passages.size]
        openAt(target.anchor, target.key)
    }

    fun choose(choice: CoverageMetricChoice) {
        workspace.specificationMeasure = choice
        workspace.specificationVisit = null
        selected = null
        page = 0
    }

    fun record(decision: CoverageDecision, action: String, reason: String, proposal: String) {
        val intent = owner
        workspace.viewModelScope.launch {
            if (!active(intent)) return@launch
            val id = java.util.UUID.randomUUID().toString()
            val change = org.json.JSONObject()
                .put("request_id", id).put("decision", decision.id).put("fingerprint", decision.fingerprint)
                .put("action", action).put("rationale", reason)
                .put("revision", if (action == "revise") proposal else org.json.JSONObject.NULL)
            val command = org.json.JSONObject().put("change", change)
                .put("expected_head", decision.head ?: org.json.JSONObject.NULL)
            try {
                workspace.recordCoverageDecision(command, id)
                if (active(intent)) refresh.trySend(Unit)
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                if (active(intent)) notice = error.message ?: "The decision review is unavailable."
            }
        }
    }

    Box {
        val metric = reading?.metric(metricChoice)?.takeIf { ready }
        val total = metric?.let { it.covered.size + it.uncovered.size + if (metricChoice == CoverageMetricChoice.Provenance) it.unknown.size else 0 }
        Row(Modifier.heightIn(min = 26.dp).wrapContentHeight().clickable(enabled = ready, role = Role.Button) { inspect() }
            .semantics {
                contentDescription = "Specification coverage"
                stateDescription = metric?.title(metricChoice.title, metricChoice == CoverageMetricChoice.Provenance).orEmpty()
            }, verticalAlignment = Alignment.CenterVertically) {
            PaneStatusText("◌")
            PaneStatusText(if (metric == null) "" else " ${metric.covered.size}/$total", Modifier.width(32.dp))
        }
        DropdownMenu(expanded = showing && ready, onDismissRequest = { showing = false }) {
            Column(Modifier.widthIn(max = 320.dp).padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                Text("Specification coverage", style = MaterialTheme.typography.titleSmall)
                if (notice.isNotEmpty()) Text(notice)
                reading?.let { graph ->
                    FilterChip(selected = metricChoice == CoverageMetricChoice.Requirements,
                        onClick = { choose(CoverageMetricChoice.Requirements) },
                        label = { Text(graph.requirements.title("Requirements")) })
                    FilterChip(selected = metricChoice == CoverageMetricChoice.Specification,
                        onClick = { choose(CoverageMetricChoice.Specification) },
                        label = { Text(graph.specification.title("Specification")) })
                    graph.humanReview?.let { review ->
                        FilterChip(selected = metricChoice == CoverageMetricChoice.Review,
                            onClick = { choose(CoverageMetricChoice.Review) },
                            label = { Text(review.title("Human review")) })
                    }
                    graph.verification?.let { checks ->
                        FilterChip(selected = metricChoice == CoverageMetricChoice.Verification,
                            onClick = { choose(CoverageMetricChoice.Verification) },
                            label = { Text(checks.title("Verification")) })
                    }
                    graph.provenance?.let { provenance ->
                        FilterChip(selected = metricChoice == CoverageMetricChoice.Provenance,
                            onClick = { choose(CoverageMetricChoice.Provenance) },
                            label = { Text(provenance.title("Provenance", includeUnknown = true)) })
                    }
                    if (!projection?.passages.isNullOrEmpty()) Row {
                        TextButton(onClick = { navigate(-1) }) { Text("Previous passage") }
                        TextButton(onClick = { navigate(1) }) { Text("Next passage") }
                    }
                    when (metricChoice) {
                        CoverageMetricChoice.Verification ->
                            Text("Passing checks out of requirements and implemented behaviors with resolved evidence.")
                        CoverageMetricChoice.Provenance ->
                            Text("Traced recorded goals out of all implemented behaviors.")
                        else -> Unit
                    }
                    val node = selected?.let(graph.nodes::get)
                    if (node == null) {
                        val rows = when (metricChoice) {
                            CoverageMetricChoice.Requirements -> graph.requirements.rows
                            CoverageMetricChoice.Specification -> graph.specification.rows
                            CoverageMetricChoice.Review -> graph.decisions.map { it.id to it.label }
                            CoverageMetricChoice.Verification -> graph.verification?.rows.orEmpty()
                            CoverageMetricChoice.Provenance -> graph.provenance?.rows.orEmpty()
                        }
                        val start = page * 8
                        for ((id, state) in rows.drop(start).take(8)) {
                            TextButton(onClick = { selected = id }) { Text((graph.nodes[id]?.title ?: id) + " · " + state) }
                        }
                        if (rows.size > 8) Row {
                            TextButton(onClick = { page-- }, enabled = page > 0) { Text("Previous") }
                            TextButton(onClick = { page++ }, enabled = start + 8 < rows.size) { Text("Next") }
                        }
                    } else {
                        TextButton(onClick = { selected = null }) { Text("Back to coverage results") }
                        Text(node.title, style = MaterialTheme.typography.titleSmall)
                        if (metricChoice == CoverageMetricChoice.Verification) {
                            graph.verificationEvidence[node.id]?.let { VerificationEvidenceDetails(it, graph.nodes, ::open) }
                        }
                        if (metricChoice == CoverageMetricChoice.Provenance) {
                            graph.provenanceEvidence[node.id]?.let { ProvenanceEvidenceDetails(it, graph.nodes, ::open) }
                        }
                        graph.decisions.firstOrNull { it.id == node.id }?.let { decision ->
                            key(decision.id, decision.head, decision.fingerprint, owner) {
                                CoverageDecisionReview(decision, graph.nodes, workspace.canRecordCoverageDecision,
                                    open = ::open, record = { action, reason, proposal -> record(decision, action, reason, proposal) })
                            }
                        }
                        node.passage?.takeIf { node.anchorState == "current" }?.let { passage ->
                            TextButton(onClick = { open(passage) }) { Text("Open passage") }
                        }
                        for (edge in graph.edges.filter { it.from == node.id || it.to == node.id }) {
                            val outgoing = edge.from == node.id
                            val neighbor = graph.nodes[if (outgoing) edge.to else edge.from]
                            val direction = if (outgoing) "Outgoing" else "Incoming"
                            Text("$direction · ${edge.relationship} · ${neighbor?.title.orEmpty()}")
                            Text("${edge.claim} evidence · ${edge.anchorState} anchor. ${edge.reason}")
                            if (neighbor != null) {
                                neighbor.passage?.takeIf { neighbor.anchorState == "current" }?.let { passage ->
                                    TextButton(onClick = { open(passage) }) { Text("Open " + neighbor.title) }
                                }
                                TextButton(onClick = { selected = neighbor.id }) { Text("Inspect " + neighbor.title) }
                            }
                        }
                    }
                }
            }
        }
    }
}


@Composable private fun CoverageDecisionReview(
    decision: CoverageDecision, nodes: Map<String, SpecificationCoverageNode>, canRecord: Boolean,
    open: (CoveragePassage) -> Unit, record: (String, String, String) -> Unit,
) {
    val keyboard = androidx.compose.ui.platform.LocalSoftwareKeyboardController.current
    var action by remember { mutableStateOf("request-justification") }
    var reason by remember { mutableStateOf("") }
    var proposal by remember { mutableStateOf("") }
    var choosing by remember { mutableStateOf(false) }
    var showHistory by remember { mutableStateOf(false) }
    var showAffected by remember { mutableStateOf(decision.impact <= 3) }
    val actions = listOf("approve" to "Approve", "revise" to "Revise", "reject" to "Reject",
        "request-justification" to "Request justification", "defer" to "Defer")
    Text(decision.label + " · " + decision.impact + " affected artifacts",
        modifier = Modifier.semantics { contentDescription = "Decision status " + decision.label })
    Text(if (decision.evidenceRisk) "Some supporting evidence needs review." else "Connected evidence is current and explicit.")
    TextButton(onClick = { showAffected = !showAffected },
        modifier = Modifier.semantics { stateDescription = if (showAffected) "Expanded" else "Collapsed" }) {
        Text("Affected artifacts")
    }
    if (showAffected) {
        for (id in decision.affected.filter { it != decision.id }) {
            val node = nodes[id] ?: continue
            Text(node.title + " · " + node.anchorState)
            val passage = node.passage
            if (node.anchorState == "current" && passage != null) {
                TextButton(onClick = { open(passage) }) { Text("Open " + node.title) }
            }
        }
    }
    if (canRecord) {
        Box {
            TextButton(onClick = { choosing = true }) { Text("Review action · " + actions.first { it.first == action }.second) }
            DropdownMenu(expanded = choosing, onDismissRequest = { choosing = false }) {
                for ((key, label) in actions) {
                    val enabled = when (key) {
                        "approve" -> decision.eligible
                        "revise", "reject" -> decision.anchorCurrent
                        else -> true
                    }
                    DropdownMenuItem(text = { Text(label) }, enabled = enabled,
                        onClick = { action = key; choosing = false })
                }
            }
        }
        TextButton(onClick = { keyboard?.hide(); record(action, reason, proposal) },
            enabled = reason.isNotBlank() && (action != "revise" || proposal.isNotBlank())) { Text("Record review") }
        OutlinedTextField(reason, { reason = it.take(2_000) }, label = { Text("Review reason") })
        if (action == "revise") {
            OutlinedTextField(proposal, { proposal = it.take(2_000) }, label = { Text("Proposed decision") })
        }
    }
    if (decision.history.isNotEmpty()) {
        TextButton(onClick = { showHistory = !showHistory }) { Text("Decision review history") }
        if (showHistory) for (item in decision.history) {
            val review = item.getJSONObject("review")
            val kind = review.getString("action")
            Text(actions.find { it.first == kind }?.second ?: kind)
            Text(review.getString("rationale"))
            if (!review.isNull("revision")) Text(review.getString("revision"))
        }
    }
}


@Composable private fun VerificationEvidenceDetails(
    row: org.json.JSONObject, nodes: Map<String, SpecificationCoverageNode>, open: (CoveragePassage) -> Unit,
) {
    Text("Verification evidence", style = MaterialTheme.typography.titleSmall)
    Text(row.getString("status").replace('-', ' '))
    val checks = row.getJSONArray("checks")
    for (index in 0 until checks.length()) {
        val check = checks.getJSONObject(index)
        val test = nodes[check.getString("test")]
        Text((test?.title ?: check.getString("test")) + " · " + check.getString("status").replace('-', ' '))
        check.optJSONObject("receipt")?.let { receipt ->
            val paths = receipt.getJSONArray("compared_inputs")
            Text("Run " + receipt.getString("id") + " · " + receipt.getString("collector") + " · " + receipt.getString("case"))
            Text("Compared " + List(paths.length(), paths::getString).joinToString(", ") + ". " +
                receipt.getInt("uncompared_inputs") + " other captured inputs.")
        }
        test?.passage?.takeIf { test.anchorState == "current" }?.let { passage ->
            TextButton(onClick = { open(passage) }) { Text("Open test") }
        }
    }
}

@Composable private fun ProvenanceEvidenceDetails(
    row: org.json.JSONObject, nodes: Map<String, SpecificationCoverageNode>, open: (CoveragePassage) -> Unit,
) {
    Text("Provenance evidence", style = MaterialTheme.typography.titleSmall)
    val passages = row.getJSONArray("passages")
    for (index in 0 until passages.length()) {
        val passage = passages.getJSONObject(index)
        val artifact = nodes[passage.getString("implementation")]
        val evidence = passage.getJSONObject("evidence")
        Text((artifact?.title ?: passage.getString("implementation")) + " · " + evidence.getString("status").replace('-', ' '))
        artifact?.passage?.takeIf { artifact.anchorState == "current" }?.let { value ->
            TextButton(onClick = { open(value) }) { Text("Open implementation") }
        }
        val receipts = evidence.getJSONArray("receipts")
        for (receiptIndex in 0 until receipts.length()) {
            val receipt = receipts.getJSONObject(receiptIndex)
            Text(receipt.getString("session") + " · recorded write line " + receipt.getInt("write_line"))
            if (!receipt.getBoolean("ambiguous")) {
                promptRef(receipt, "immediate_prompt")?.let { prompt ->
                    TextButton(onClick = { open(CoveragePassage(prompt.session, prompt.line, prompt.line, "", prompt)) }) {
                        Text("Open recorded instruction")
                    }
                }
                promptRef(receipt, "originating_goal")?.let { prompt ->
                    TextButton(onClick = { open(CoveragePassage(prompt.session, prompt.line, prompt.line, "", prompt)) }) {
                        Text("Open originating goal")
                    }
                }
            }
        }
    }
}
// A floating status action keeps the existing editor mounted while the
// workspace reads evidence for the selected saved revision.
@Composable private fun RecordedInstructionInspection(workspace: Workspace, buffer: DocumentBuffer, tab: String) {
    val server = workspace.engine
    val path = buffer.file.path
    val revision = buffer.sourceRevision
    val mount = workspace.sourceNavigationEpoch
    val ready = server != null && !buffer.dirty && !buffer.startupObservation && !buffer.isUntitledDraft && !buffer.resourceDeleted
    var showing by remember(buffer, server, path, revision, mount) { mutableStateOf(false) }
    var traces by remember { mutableStateOf<List<RecordedInstructionTrace>>(emptyList()) }
    var notice by remember { mutableStateOf("") }
    var page by remember { mutableIntStateOf(0) }
    var selectedGoal by remember(buffer, server, path, revision, mount) { mutableStateOf<Pair<RecordedPrompt, String>?>(null) }
    fun active() = showing && workspace.engine === server && workspace.sourceNavigationEpoch == mount &&
        workspace.bufferForTab(tab) === buffer && buffer.sourceRevision == revision && buffer.file.path == path && !buffer.dirty

    LaunchedEffect(showing, buffer, server, path, revision, mount) {
        if (!ready || !active() || server == null) return@LaunchedEffect
        notice = "Reading the saved instruction trace…"
        val source = buffer.text
        try {
            val reply = server.request("GET", "/api/blame?recorded_only=true&instruction_trace=true&path=" +
                java.net.URLEncoder.encode(path, "UTF-8"))
            val currentTraces = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
                recordedAuthorship(reply, path, source)?.instructionTrace
            }
            if (!active()) return@LaunchedEffect
            traces = currentTraces ?: emptyList()
            notice = when {
                currentTraces == null -> "Instruction trace unavailable for this revision."
                currentTraces.isEmpty() -> "No matching recorded instruction is available."
                else -> ""
            }
        } catch (error: kotlinx.coroutines.CancellationException) {
            throw error
        } catch (error: Exception) {
            if (active()) notice = error.message ?: "Instruction trace unavailable."
        }
    }

    fun open(prompt: RecordedPrompt) {
        workspace.viewModelScope.launch {
            if (!active()) return@launch
            try {
                val folder = prompt.session.substringBeforeLast('/', "")
                val file = workspace.workspaceFolder(folder)?.firstOrNull { it.path == prompt.session && !it.dir }
                    ?: error("The recorded session is no longer listed in Files.")
                val target = workspace.loadBuffer(file)
                val source = target.text
                val matches = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { prompt.matches(source) }
                if (!active()) return@launch
                check(matches && target.text == source) { "The recorded instruction changed. Reopen the inspection to refresh it." }
                workspace.openSemanticLocation(SemanticLocation(languageURI(prompt.session), prompt.line - 1, 0),
                    expectedSource = source, isCurrent = ::active, onRevealed = { showing = false })
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                if (active()) notice = error.message ?: "The recorded instruction is unavailable."
            }
        }
    }

    Box {
        if (ready) PaneStatusAction("Instructions", "Inspect instructions") {
            traces = emptyList()
            notice = "Reading the saved instruction trace…"
            page = 0
            selectedGoal = null
            showing = true
        }
        DropdownMenu(expanded = showing && ready, onDismissRequest = { showing = false }) {
            Column(Modifier.widthIn(max = 320.dp).padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                val selected = selectedGoal
                if (selected != null && server != null) {
                    key(selected) {
                        GoalSpecificityReview(server, selected.first, selected.second,
                            current = { active() && selectedGoal == selected },
                            back = { selectedGoal = null })
                    }
                } else {
                Text("Recorded instructions", style = MaterialTheme.typography.titleSmall)
                if (notice.isNotEmpty()) Text(notice)
                for (trace in traces.drop(page * 10).take(10)) {
                    Text(if (trace.first == trace.last) "Line ${trace.first}" else "Lines ${trace.first}–${trace.last}")
                    if (trace.ambiguous) Text("Overlapping write receipts. Instruction attribution is unknown.")
                    if (trace.immediate != null) TextButton(onClick = { open(trace.immediate) }) { Text("Open recorded instruction") }
                    else Text("Immediate instruction unknown.")
                    if (trace.immediate != null) TextButton(onClick = { selectedGoal = trace.immediate to "Immediate specificity" }) {
                        Text("Immediate specificity")
                    }
                    if (trace.branch != null) TextButton(onClick = { open(trace.branch) }) { Text("Open branch opening prompt") }
                    if (trace.goal != null) TextButton(onClick = { open(trace.goal) }) { Text("Open originating goal") }
                    else Text("Originating goal unknown.")
                    if (trace.goal != null) TextButton(onClick = { selectedGoal = trace.goal to "Originating goal specificity" }) {
                        Text("Originating goal specificity")
                    }
                }
                if (traces.size > 10) Row {
                    TextButton(onClick = { page-- }, enabled = page > 0) { Text("Previous") }
                    TextButton(onClick = { page++ }, enabled = (page + 1) * 10 < traces.size) { Text("Next") }
                }
                }
            }
        }
    }
}

@Composable private fun GoalSpecificityReview(
    server: Engine, prompt: RecordedPrompt, title: String, current: () -> Boolean, back: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    var reading by remember { mutableStateOf<org.json.JSONObject?>(null) }
    var evidence by remember { mutableStateOf<Map<String, String>>(emptyMap()) }
    var reason by remember { mutableStateOf("") }
    var notice by remember { mutableStateOf("") }
    var busy by remember { mutableStateOf(false) }
    var form by remember { mutableStateOf(false) }
    var challenge by remember { mutableStateOf(false) }
    var history by remember { mutableStateOf(false) }
    val fields = listOf("decision" to "Decision authority evidence", "outcome" to "Desired outcome",
        "reference" to "Reference artifacts", "criteria" to "Acceptance criteria",
        "scope" to "Scope", "evaluation" to "Independent evaluation evidence")
    val choices = listOf("unknown" to "Unknown", "reproduce" to "Reproduce a defined result",
        "satisfy-criteria" to "Match behavior or satisfy explicit criteria",
        "choose-solution" to "Choose how to reach a defined outcome",
        "define-outcome" to "Choose a result and solution for a broad problem",
        "choose-problem-and-solution" to "Choose the problem and solution")

    suspend fun exchange(change: org.json.JSONObject? = null) {
        if (!current() || busy) return
        busy = true
        notice = if (change == null) "Reading specificity evidence…" else "Saving review…"
        try {
            val body = org.json.JSONObject().put("prompt", prompt.wire())
                .put("expected_head", reading?.opt("head") ?: org.json.JSONObject.NULL)
                .put("change", change ?: org.json.JSONObject.NULL)
            val next = server.request("POST", "/api/goal-specificity", body)
            if (!current()) return
            reading = next
            next.optJSONObject("evidence")?.let { saved ->
                evidence = saved.keys().asSequence().associateWith { saved.getString(it) }
            }
            if (change?.optString("action") == "challenge") reason = ""
            notice = ""
        } catch (error: kotlinx.coroutines.CancellationException) {
            throw error
        } catch (error: Exception) {
            if (current()) notice = error.message ?: "Specificity review unavailable."
        } finally {
            busy = false
        }
    }

    LaunchedEffect(prompt) { exchange() }
    TextButton(onClick = back) { Text("Back to instructions") }
    Text(title, style = MaterialTheme.typography.titleSmall)
    if (notice.isNotEmpty()) Text(notice)
    reading?.let { value ->
        Text(value.getString("prompt_text"))
        Text(value.getString("specificity") + if (value.getBoolean("challenged")) " · Challenged" else "")
        Text(value.getString("rationale"))
        value.optJSONObject("automatic")?.let { automatic ->
            Text("Automatic assessment · " + automatic.getString("model"))
        }
        TextButton(onClick = { form = !form }) { Text("Review specificity evidence") }
        if (form) {
            Text("Decisions delegated by the prompt")
            for ((key, label) in choices) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    RadioButton(selected = (evidence["authority"] ?: "unknown") == key,
                        onClick = { evidence = evidence + ("authority" to key) })
                    Text(label)
                }
            }
            for ((key, label) in fields) OutlinedTextField(
                value = evidence[key].orEmpty(), onValueChange = { evidence = evidence + (key to it) },
                label = { Text(label) }, modifier = Modifier.fillMaxWidth(),
            )
            TextButton(enabled = !busy && fields.any { !evidence[it.first].isNullOrBlank() },
                onClick = { scope.launch {
                    val captured = fields.associate { (key, _) -> key to evidence[key].orEmpty() } +
                        ("authority" to (evidence["authority"] ?: "unknown"))
                    exchange(org.json.JSONObject().put("action", "assess").put("evidence", org.json.JSONObject(captured)))
                } }) { Text("Save assessment") }
        }
        if (!value.isNull("head")) {
            TextButton(onClick = { challenge = !challenge }) { Text("Challenge assessment") }
            if (challenge) {
                OutlinedTextField(reason, { reason = it }, label = { Text("Reason for challenge") })
                TextButton(enabled = !busy && reason.isNotBlank(), onClick = {
                    scope.launch { exchange(org.json.JSONObject().put("action", "challenge").put("reason", reason)) }
                }) { Text("Record challenge") }
            }
            TextButton(onClick = { history = !history }) { Text("Review history") }
            if (history) {
                val events = value.getJSONArray("history")
                for (index in 0 until events.length()) {
                    val change = events.getJSONObject(index).getJSONObject("change")
                    Text(when (change.getString("action")) {
                        "challenge" -> change.getString("reason")
                        "automatic" -> "Automatic assessment · " + change.getJSONObject("evidence").getString("decision")
                        else -> "Assessment · " + change.getJSONObject("evidence").getString("decision")
                    })
                }
            }
        }
    }
}

@Composable private fun PaneContent(
    workspace: Workspace, tab: String?, group: String, compact: Boolean = false, onOpenFile: ((FileNode) -> Unit)? = null,
) {
    val conversation = workspace.agentSession(tab)
    if (conversation != null) { key(conversation) { AgentPane(workspace.engine, conversation, workspace) }; return }
    val path = (tab?.let(::tabIdentity) as? SourceTabIdentity.Source)?.path
    val type = path?.let(::mediaType)
    if (path != null && type != null) {
        NativeMediaPreview(workspace.engine?.mediaUrl(path), path, type.startsWith("video/"), Modifier.fillMaxSize())
        return
    }
    when (tab) {
        "files" -> Column(Modifier.fillMaxSize()) {
            Column(Modifier.weight(1f).fillMaxWidth().verticalScroll(rememberScrollState()).padding(5.dp)) {
                key(workspace.sourceNavigationEpoch) { FileRows(listOf(FileNode(workspace.filesRoot, "", true, workspace.rootFiles, null, null)), workspace, onOpenFile = onOpenFile) }
            }
            PaneStatusBar {
                PaneStatusText(workspace.directoryScope.ifEmpty { workspace.filesRoot }, Modifier.weight(1f))
                PaneStatusAction("New Project Here…", "New Project Here") {
                    workspace.requestProject(workspace.directoryScope)
                }
                if (workspace.filesRefreshing) {
                    PaneStatusText("Refreshing…")
                } else if (workspace.filesRefreshError.isNotEmpty()) {
                    PaneStatusText("Couldn’t refresh", Modifier.semantics { contentDescription = workspace.filesRefreshError })
                    PaneStatusAction("Retry", "Retry Files refresh") { workspace.viewModelScope.launch { workspace.refresh() } }
                }
            }
        }
        "commit" -> GitReviewView(workspace, commitPane = true)
        "terminal" -> TerminalPane(workspace, workspace.terminal)
        "debug-terminal" -> TerminalPane(workspace, workspace.debugTerminal)
        "agent-history" -> {
            val epoch = workspace.sourceNavigationEpoch
            val engine = workspace.engine
            val root = engine?.sourceRootAddress
            val id = engine?.sourceWorkspaceID
            key(epoch, root, id) {
                AgentHistoryPane(workspace.agent, engine, {
                    workspace.sourceNavigationEpoch == epoch && workspace.engine === engine &&
                        engine?.sourceRootAddress == root && engine?.sourceWorkspaceID == id
                }) { workspace.openConversation(it) }
            }
        }
        "agent" -> AgentPane(workspace.engine, workspace.agent, workspace)
        null -> Column(Modifier.fillMaxSize()) {
            Text(if (compact) "Open a file from Files" else "Open a file or move a tab here", modifier = Modifier.weight(1f).padding(16.dp), color = MaterialTheme.colorScheme.onSurfaceVariant)
            PaneStatusBar()
        }
        else -> workspace.bufferForTab(tab)?.let { buffer ->
            Column(Modifier.fillMaxSize()) {
                val server = workspace.engine
                val path = buffer.file.path
                val revision = buffer.sourceRevision
                val ready = !buffer.dirty && !buffer.startupObservation && !buffer.isUntitledDraft && !buffer.resourceDeleted
                LaunchedEffect(buffer, server, path, revision, buffer.hash, ready) {
                    buffer.recordedAuthorship = null
                    if (!ready || server == null) return@LaunchedEffect
                    val source = buffer.text
                    val reading = try {
                        val raw = server.request("GET", "/api/blame?recorded_only=true&path=" + java.net.URLEncoder.encode(path, "UTF-8"))
                        kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { recordedAuthorship(raw, path, source) }
                    } catch (error: kotlinx.coroutines.CancellationException) {
                        throw error
                    } catch (_: Exception) { null }
                    if (reading != null && workspace.engine === server && buffer.file.path == path && buffer.sourceRevision == revision) {
                        buffer.recordedAuthorship = Triple(revision, path, reading)
                    }
                }
                val sourceModifier = Modifier.weight(1f).fillMaxWidth()
                WorkspaceFileEditor(buffer, sourceModifier, server, current = { workspace.engine === server },
                    focus = { workspace.focused = group },
                    save = { workspace.viewModelScope.launch { workspace.save() } }) {
                    LanguageEditor(buffer, workspace.debugger.takeUnless { buffer.startupObservation },
                        sourceModifier.onFocusChanged { if (it.isFocused) workspace.focused = group },
                        buildWorkspace = workspace,
                        showRunTerminal = { id ->
                            if (server != null && workspace.engine === server) {
                                workspace.terminal.id = id
                                workspace.show("terminal")
                            }
                        })
                }
                EmbeddedMedia(buffer, server)
                if (buffer.error.isNotEmpty()) Text(buffer.error, color = MaterialTheme.colorScheme.error, fontSize = 12.sp, modifier = Modifier.padding(6.dp))
                PaneStatusBar {
                    PaneStatusText(editorPosition(buffer), Modifier.weight(1f))
                    RecordedAuthorshipLegend(buffer)
                    RecordedInstructionInspection(workspace, buffer, tab)
                    SpecificationCoverageInspection(workspace, buffer, tab)
                    PaneStatusText(editorSaveState(buffer))
                }
            }
        }
    }
}
private data class FileNameDecoration(val dirty: Boolean, val git: Boolean, val problem: Boolean) {
    val description get() = listOfNotNull(
        "Unsaved changes".takeIf { dirty },
        "Uncommitted changes".takeIf { git },
        "Problems reported".takeIf { problem },
    ).joinToString(", ")
}

@Composable private fun DecoratedFileName(
    name: String, decoration: FileNameDecoration, defaultColor: androidx.compose.ui.graphics.Color, modifier: Modifier,
) {
    val problemColor = MaterialTheme.colorScheme.error
    var layout by remember { mutableStateOf<androidx.compose.ui.text.TextLayoutResult?>(null) }
    Text(FILE_LABEL_PREFIX + name + if (decoration.dirty) " *" else "",
        fontSize = 13.sp,
        color = if (decoration.git) MaterialTheme.colorScheme.tertiary else defaultColor,
        onTextLayout = { layout = it },
        modifier = modifier.drawWithContent {
            drawContent()
            if (decoration.problem) layout?.let { text ->
                for (line in 0 until text.lineCount) {
                    val y = (text.getLineBaseline(line) + 2.dp.toPx()).coerceAtMost(size.height - 1.dp.toPx())
                    drawLine(problemColor, Offset(text.getLineLeft(line), y),
                        Offset(text.getLineRight(line), y), strokeWidth = 1.dp.toPx())
                }
            }
        })
}

@OptIn(ExperimentalFoundationApi::class)
@Composable private fun FileContextLabel(
    file: FileNode, workspace: Workspace, tab: String? = null,
    modifier: Modifier = Modifier, open: () -> Unit,
    label: @Composable (Modifier, FileNameDecoration) -> Unit,
) {
    val epoch = workspace.sourceNavigationEpoch
    val clipboard = androidx.compose.ui.platform.LocalContext.current
        .getSystemService(android.content.Context.CLIPBOARD_SERVICE) as android.content.ClipboardManager
    var showing by remember(epoch, file.path) { mutableStateOf(false) }
    var renaming by remember(epoch, file.path) { mutableStateOf(false) }
    var name by remember(epoch, file.path) { mutableStateOf(file.name) }
    val decoration = FileNameDecoration(workspace.buffers[file.path]?.dirty == true,
        workspace.fileHasUncommittedChanges(file.path), workspace.fileHasProblems(file.path))
    val interaction = Modifier.pointerInput(epoch, file.path) {
        awaitPointerEventScope {
            var secondary = false
            while (true) {
                val event = awaitPointerEvent(PointerEventPass.Initial)
                val down = event.buttons.isSecondaryPressed
                if (down && !secondary) {
                    event.changes.forEach { it.consume() }
                    showing = true
                }
                secondary = down
            }
        }
    }.combinedClickable(onClick = open, onLongClickLabel = "File actions", onLongClick = { showing = true })
        .semantics { if (decoration.description.isNotEmpty()) stateDescription = decoration.description }
    Box(modifier) {
        label(interaction, decoration)
        DropdownMenu(expanded = showing, onDismissRequest = { showing = false }) {
            DropdownMenuItem(text = { Text(if (tab == null) "Open file" else "Close tab") }, onClick = {
                showing = false
                if (tab == null) open() else workspace.close(tab)
            })
            DropdownMenuItem(text = { Text("Copy relative path") }, onClick = {
                showing = false
                clipboard.setPrimaryClip(ClipData.newPlainText("File path", file.path))
            })
            DropdownMenuItem(text = { Text("File history") }, onClick = {
                showing = false
                workspace.showReview = false
                workspace.showAttribution = false
                workspace.gitHistory.close()
                workspace.gitHistory = GitHistoryModel(GitHistoryRequest.Log(file.path))
                workspace.showHistory = true
            })
            HorizontalDivider()
            val writable = workspace.fileMenuWritable(file)
            DropdownMenuItem(text = { Text("Rename…") }, enabled = writable, onClick = {
                showing = false
                name = file.name
                renaming = true
            })
            DropdownMenuItem(text = { Text("Delete…", color = if (writable) MaterialTheme.colorScheme.error else Color.Unspecified) },
                enabled = writable, onClick = {
                    showing = false
                    workspace.runCommand { workspace.reviewFileAction(file, epoch) }
                })
        }
    }
    if (renaming) AlertDialog(
        onDismissRequest = { renaming = false },
        title = { Text("Rename ${file.path}") },
        text = { OutlinedTextField(name, { name = it }, label = { Text("New name") }, singleLine = true) },
        confirmButton = {
            TextButton(enabled = !fileRenameInvalid(file, name), onClick = {
                val destination = name
                renaming = false
                workspace.runCommand { workspace.reviewFileAction(file, epoch, destination) }
            }) { Text("Review rename") }
        },
        dismissButton = { TextButton(onClick = { renaming = false }) { Text("Cancel") } },
    )
}

// Branches draw in child indentation, using the measured subtree height and Material outline color.
// The final sibling ends at its first text line; decoration never adds an input target.
@OptIn(ExperimentalFoundationApi::class)
@Composable private fun FileRows(
    nodes: List<FileNode>, workspace: Workspace, nested: Boolean = false, onOpenFile: ((FileNode) -> Unit)? = null,
) {
    val scope = rememberCoroutineScope()
    val guide = MaterialTheme.colorScheme.outlineVariant
    nodes.forEachIndexed { index, node ->
        key(node.path) {
            var expanded by remember(workspace.directoryScope) { mutableStateOf(node.path.isEmpty() ||
                workspace.directoryScope == node.path || workspace.directoryScope.startsWith(node.path + "/")) }
            Column(Modifier.drawWithContent {
                drawContent()
                if (nested) {
                    val x = 4.dp.toPx()
                    val y = 13.sp.toPx() * 0.6f + 4.dp.toPx()
                    drawLine(guide, Offset(x, 0f), Offset(x, if (index == nodes.lastIndex) y else size.height), 1.dp.toPx())
                    drawLine(guide, Offset(x, y), Offset(11.dp.toPx(), y), 1.dp.toPx())
                }
            }.padding(start = if (nested) 12.dp else 0.dp)) {
                val count = workspace.specificationCount(node.path)
                var folderMenu by remember(workspace.sourceNavigationEpoch, node.path) { mutableStateOf(false) }
                Row(Modifier.fillMaxWidth().then(if (node.dir) Modifier.pointerInput(workspace.sourceNavigationEpoch, node.path) {
                    awaitPointerEventScope {
                        var secondary = false
                        while (true) {
                            val event = awaitPointerEvent(PointerEventPass.Initial)
                            val down = event.buttons.isSecondaryPressed
                            if (down && !secondary) { event.changes.forEach { it.consume() }; folderMenu = true }
                            secondary = down
                        }
                    }
                }.combinedClickable(
                    onClick = { expanded = !expanded },
                    onLongClickLabel = "Folder actions",
                    onLongClick = { folderMenu = true }
                ) else Modifier)
                    .semantics { if (count != null) stateDescription = "$count matching coverage " + if (count == 1) "entry" else "entries" },
                    verticalAlignment = Alignment.CenterVertically) {
                    if (node.dir) {
                        Box(Modifier.weight(1f)) {
                            Text((if (expanded) "▾ " else "▸ ") + node.name, fontSize = 13.sp,
                                modifier = Modifier.padding(vertical = 4.dp))
                            DropdownMenu(folderMenu, onDismissRequest = { folderMenu = false }) {
                                val writable = workspace.engine?.sourceWorkspaceID != null && !workspace.windowConnectionLost
                                DropdownMenuItem(text = { Text("New file…") }, enabled = writable, onClick = {
                                    folderMenu = false; expanded = true; workspace.requestFolderCreation(node.path)
                                })
                                DropdownMenuItem(text = { Text("New folder…") }, enabled = writable, onClick = {
                                    folderMenu = false; expanded = true; workspace.requestFolderCreation(node.path, directory = true)
                                })
                                workspace.engine?.folderFileTemplates.orEmpty().forEach { template ->
                                    DropdownMenuItem(text = { Text("New " + template.label + "…") }, enabled = writable, onClick = {
                                        folderMenu = false; expanded = true; workspace.requestFolderCreation(node.path, template = template)
                                    })
                                }
                                DropdownMenuItem(text = { Text("New Project Here…") }, onClick = {
                                    folderMenu = false
                                    workspace.requestProject(node.path)
                                })
                            }
                        }
                    } else {
                        FileContextLabel(node, workspace, modifier = Modifier.weight(1f),
                            open = { if (onOpenFile != null) onOpenFile(node) else scope.launch { workspace.open(node) } }) { click, decoration ->
                            DecoratedFileName(node.name, decoration, MaterialTheme.colorScheme.onSurface,
                                click.fillMaxWidth().padding(vertical = 4.dp))
                        }
                        FileProjectRail(node, workspace)
                    }
                    Text(count?.toString().orEmpty(), color = MaterialTheme.colorScheme.onSurfaceVariant,
                        fontSize = 12.sp, modifier = Modifier.width(20.dp).clearAndSetSemantics {}, textAlign = TextAlign.End)
                }
                if (node.dir && expanded) FileRows(node.children, workspace, nested = true, onOpenFile = onOpenFile)
            }
        }
    }
}
</ui:copy>

Only executable declarations, equations, receipts and the paused line create
right-side actions. The left number gutter toggles provisional code breakpoints;
DAP binds, relocates or refuses them. Keep their dot visible beside the number.
The right divider changes the number of columns. Free rows below an action are
usable until the next populated row; only then reserve an overflow slot.
Overflow opens just an icon grid. Equation and debugger details have their own
explicit actions and do not become overflow content.

## Inspect saved package dependencies from Files

Package results belong to the engine and workspace that opened the menu. Group
resolved packages by their saved target identity so following a dependency stays
in the correct target. Page long lists within the same floating menu.
Restore uses the hash from that reading and the ordinary terminal. Each open
menu accepts one restore request so an uncertain reply does not launch a retry.

Solutions use the same Files row pattern for provider-owned project membership.
Open only listed workspace files and submit the inspected hash and selected
configuration to Build. A confirmed process opens in the existing Terminal.

Membership planning uses the saved solution fingerprint even when the solution
is empty and has no build action. Dismissing Projects cancels preparation.
Only an acquired editor with the exact saved preimage can enter source review,
where Apply creates a draft and the ordinary guarded Save writes the file.

Package edit planning takes a saved manifest fingerprint and returns exact
before and after text. Acquire the ordinary editor only after the response,
then compare the saved preimage and editor ownership again before offering the
patch. The existing source draft review owns Apply, workspace Undo and Save.

<ui:copy id="simple-android-package-reading">
private enum class FileProjectAction(val glyph: String) { Projects("▤"), Packages("▤"), Profile("◷") }

@Composable private fun FileProjectRail(node: FileNode, workspace: Workspace) {
    val actions = buildList {
        if (node.projectMembers) add(FileProjectAction.Projects)
        if (node.projectPackages) add(FileProjectAction.Packages)
        if (node.projectProfile) add(FileProjectAction.Profile)
    }
    if (actions.isEmpty()) return

    val server = workspace.engine
    val identity = server?.sourceWorkspaceID
    val epoch = workspace.sourceNavigationEpoch
    var expanded by remember(server, identity, epoch, node.path, actions) { mutableStateOf(false) }
    var selected by remember(server, identity, epoch, node.path, actions) { mutableStateOf<FileProjectAction?>(null) }
    fun label(action: FileProjectAction): String = when (action) {
        FileProjectAction.Projects -> "Projects in ${node.name}"
        FileProjectAction.Packages -> "Packages in ${node.name}"
        FileProjectAction.Profile -> "Profile ${node.name}"
    }
    fun choose(action: FileProjectAction) {
        expanded = false
        if (workspace.engine !== server || workspace.sourceNavigationEpoch != epoch || server?.sourceWorkspaceID != identity) return
        if (action == FileProjectAction.Profile) workspace.openPerformanceProfiles(node)
        else if (identity != null) selected = action
    }
    Box {
        val only = actions.singleOrNull()
        if (only != null) {
            GutterHint(label(only)) { GutterRailIcon(only.glyph, label(only), 24.dp) { choose(only) } }
        } else {
            val more = "More actions for ${node.name}"
            GutterHint(more) { GutterRailIcon("⋯", more, 24.dp) { expanded = true } }
            DropdownMenu(expanded = expanded, onDismissRequest = { expanded = false }) {
                Row(Modifier.padding(horizontal = 8.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    actions.forEach { action ->
                        GutterHint(label(action)) { GutterRailIcon(action.glyph, label(action), 24.dp) { choose(action) } }
                    }
                }
            }
        }
        if (node.projectMembers) ProjectMembershipMenu(node, workspace, { selected == FileProjectAction.Projects }) { selected = null }
        if (node.projectPackages) PackageReadingMenu(node, workspace, { selected == FileProjectAction.Packages }) { selected = null }
    }
}

@Composable private fun ProjectMembershipMenu(node: FileNode, workspace: Workspace, open: () -> Boolean, close: () -> Unit) {
    val visible = open()
    val scope = rememberCoroutineScope()
    val engine = workspace.engine
    val identity = engine?.sourceWorkspaceID
    val epoch = workspace.sourceNavigationEpoch
    var reading by remember(engine, identity, epoch, node.path, visible) { mutableStateOf<NativeProjectMembership?>(null) }
    var failure by remember(engine, identity, epoch, node.path, visible) { mutableStateOf<String?>(null) }
    var building by remember(engine, identity, epoch, node.path) { mutableStateOf(false) }
    var attempted by remember(engine, identity, epoch, node.path, visible) { mutableStateOf(false) }
    var selection by remember(reading) { mutableStateOf<NativeBuildConfiguration?>(null) }
    var chooseConfiguration by remember(reading) { mutableStateOf(false) }
    var packSelection by remember(reading) { mutableStateOf<NativeBuildConfiguration?>(null) }
    var choosePackConfiguration by remember(reading) { mutableStateOf(false) }
    var testSelection by remember(reading) { mutableStateOf<NativeBuildConfiguration?>(null) }
    var chooseTestConfiguration by remember(reading) { mutableStateOf(false) }
    var analyzeSelection by remember(reading) { mutableStateOf<NativeBuildConfiguration?>(null) }
    var chooseAnalyzeConfiguration by remember(reading) { mutableStateOf(false) }
    var memberLimit by remember(reading) { mutableStateOf(50) }
    var memberPath by remember(reading) { mutableStateOf("") }
    var pendingEdit by remember(reading) { mutableStateOf<Pair<String, Boolean>?>(null) }
    fun current() = workspace.engine === engine && engine?.sourceWorkspaceID == identity &&
        workspace.sourceNavigationEpoch == epoch
    fun saved() = workspace.buffers[node.path]?.let { !it.dirty && !it.saving && !it.resourceDeleted } != false

    fun launchProjectCommand(result: NativeProjectMembership, configuration: NativeBuildConfiguration?,
                             operation: NativeProjectOperation, repeatTest: String? = null) {
        if (engine == null || identity == null || building || attempted || pendingEdit != null || !current() || !saved()) return
        building = true
        attempted = true
        failure = null
        scope.launch {
            try {
                if (!current() || !saved()) return@launch
                val id = engine.buildProjectMembers(node.path, identity, result, configuration, operation, repeatTest)
                if (current()) {
                    workspace.terminal.id = id
                    workspace.terminal.error = ""
                    if (operation != NativeProjectOperation.CLEAN) {
                        workspace.watchBuild(engine, identity, node.path, id)
                    }
                    workspace.show("terminal")
                    close()
                }
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                if (current()) failure = error.message ?: "Could not start the project command."
            } finally {
                building = false
            }
        }
    }

    LaunchedEffect(engine, identity, epoch, node.path, visible) {
        if (!open() || engine == null || identity == null) return@LaunchedEffect
        try {
            val result = engine.projectMembers(node.path, identity)
            if (current()) reading = result
        } catch (error: kotlinx.coroutines.CancellationException) {
            throw error
        } catch (error: Exception) {
            if (current()) failure = error.message ?: "Could not read solution projects."
        }
    }

    // Closing Projects cancels planning and invalidates the lease before it can offer a review.
    LaunchedEffect(visible, reading, pendingEdit) {
        val (member, removing) = pendingEdit ?: return@LaunchedEffect
        val result = reading ?: return@LaunchedEffect
        if (!open() || engine == null || identity == null || !saved() || building ||
            workspace.changes.mode != null) {
            pendingEdit = null
            return@LaunchedEffect
        }
        failure = null
        val reviewSnapshot = workspace.changes.actionSnapshot
        val readingCurrent = { open() && current() && reading === result }
        val lease = workspace.sourceAcquisitionLease(external = {
            readingCurrent() && workspace.changes.mode == null && workspace.changes.actionSnapshot == reviewSnapshot
        })
        try {
            val (before, after) = engine.planProjectMemberEdit(node.path, identity, result, member, removing)
            check(lease.current(node.path)) { "The source or current review changed. Reopen Projects." }
            val buffer = workspace.loadBuffer(node)
            lease.retain(node.path, buffer)
            check(lease.current() && !buffer.dirty && !buffer.readOnly && !buffer.resourceDeleted &&
                !buffer.saving && buffer.state.composition == null && buffer.text == before &&
                !buffer.saveGuard.isNullOrEmpty()) {
                "The saved manifest changed or is read-only. Reopen Projects."
            }
            val replacement = reviewedSourceReplacement(before, after)
                ?: error("The saved manifest already matches this membership change.")
            val range = JSONObject().put("start", languagePosition(before, replacement.from))
                .put("end", languagePosition(before, replacement.to))
            val edit = JSONObject().put("changes", JSONObject().put(languageURI(node.path),
                JSONArray().put(JSONObject().put("range", range).put("newText", replacement.text))))
            workspace.changes.offer(if (removing) "Remove $member" else "Add $member",
                edit, mapOf(node.path to before), workspace, ::current)
            close()
        } catch (error: kotlinx.coroutines.CancellationException) {
            throw error
        } catch (error: Exception) {
            if (readingCurrent()) failure = error.message ?: "Could not prepare the membership change."
        } finally {
            if (readingCurrent()) pendingEdit = null
        }
    }

    Box {
        DropdownMenu(expanded = visible, onDismissRequest = close) {
            Column(Modifier.width(310.dp).heightIn(max = 460.dp).verticalScroll(rememberScrollState()).padding(8.dp)) {
                Text(node.name, style = MaterialTheme.typography.titleSmall)
                val result = reading
                if (result == null) Text(failure ?: "Reading projects…", fontSize = 12.sp)
                else {
                    val canPlan = saved() && !building && pendingEdit == null && workspace.changes.mode == null
                    if (result.members.isEmpty()) Text("This manifest declares no projects.", fontSize = 12.sp)
                    result.members.take(memberLimit).forEach { path ->
                        val listed = workspace.workspaceFolder(path.substringBeforeLast('/', ""))?.firstOrNull { it.path == path && !it.dir }
                        TextButton(enabled = listed != null, onClick = {
                            if (listed != null && current()) {
                                close()
                                scope.launch { workspace.open(listed) }
                            }
                        }) { Text(path) }
                        if (result.editHash != null) {
                            TextButton(enabled = canPlan, onClick = { pendingEdit = path to true }) {
                                Text("Review removal of $path")
                            }
                        }
                    }
                    if (result.members.size > memberLimit) TextButton(onClick = { memberLimit += 50 }) { Text("Show more projects") }
                    if (result.editHash != null) {
                        OutlinedTextField(memberPath, { memberPath = it }, label = { Text("Existing project path") },
                            singleLine = true)
                        TextButton(enabled = canPlan && memberPath.isNotEmpty(),
                            onClick = { pendingEdit = memberPath to false }) { Text("Review add project") }
                        if (pendingEdit != null) Text("Preparing review…", fontSize = 12.sp)
                        if (!saved()) Text("Save the manifest before editing membership.", fontSize = 12.sp)
                    }
                    result.lastTest?.let { test ->
                        TextButton(onClick = {
                            if (!current()) return@TextButton
                            workspace.terminal.id = test.id
                            workspace.terminal.error = ""
                            workspace.show("terminal")
                            close()
                        }) {
                            Text(test.exitCode?.let { "Last test terminal · exit $it" } ?: "Last test terminal")
                        }
                    }
                    result.coverage?.let { target ->
                        TextButton(enabled = !building && saved(), onClick = {
                            if (!current() || !saved()) return@TextButton
                            close()
                            workspace.coverage.projectTarget = target
                            workspace.showCoverage = true
                        }) { Text("Tests and coverage") }
                    }
                    if (result.buildHash != null && identity != null && engine != null) {
                        if (result.configurations.isNotEmpty()) {
                            TextButton(enabled = !building, onClick = { chooseConfiguration = !chooseConfiguration }) {
                                Text(selection?.label ?: "Default")
                            }
                            if (chooseConfiguration) {
                                TextButton(onClick = { selection = null; chooseConfiguration = false }) { Text("Default") }
                                result.configurations.forEach { configuration ->
                                    TextButton(onClick = { selection = configuration; chooseConfiguration = false }) {
                                        Text(configuration.label)
                                    }
                                }
                            }
                        }
                        result.packConfigurations?.takeIf { it.isNotEmpty() }?.let { choices ->
                            TextButton(enabled = !building, onClick = { choosePackConfiguration = !choosePackConfiguration }) {
                                Text("Pack configuration · ${packSelection?.label ?: "Default"}")
                            }
                            if (choosePackConfiguration) {
                                TextButton(onClick = { packSelection = null; choosePackConfiguration = false }) { Text("Default") }
                                choices.forEach { choice ->
                                    TextButton(onClick = { packSelection = choice; choosePackConfiguration = false }) { Text(choice.label) }
                                }
                            }
                        }
                        result.testConfigurations?.takeIf { it.isNotEmpty() }?.let { choices ->
                            TextButton(enabled = !building, onClick = { chooseTestConfiguration = !chooseTestConfiguration }) {
                                Text("Test configuration · ${testSelection?.label ?: "Default"}")
                            }
                            if (chooseTestConfiguration) {
                                TextButton(onClick = { testSelection = null; chooseTestConfiguration = false }) { Text("Default") }
                                choices.forEach { choice ->
                                    TextButton(onClick = { testSelection = choice; chooseTestConfiguration = false }) { Text(choice.label) }
                                }
                            }
                        }
                        result.analyzeConfigurations?.takeIf { it.isNotEmpty() }?.let { choices ->
                            TextButton(enabled = !building, onClick = { chooseAnalyzeConfiguration = !chooseAnalyzeConfiguration }) {
                                Text("Analyze configuration · ${analyzeSelection?.label ?: "Default"}")
                            }
                            if (chooseAnalyzeConfiguration) {
                                TextButton(onClick = { analyzeSelection = null; chooseAnalyzeConfiguration = false }) { Text("Default") }
                                choices.forEach { choice ->
                                    TextButton(onClick = { analyzeSelection = choice; chooseAnalyzeConfiguration = false }) { Text(choice.label) }
                                }
                            }
                        }
                        NativeProjectOperation.entries.filter(result::supports).forEach { operation ->
                            TextButton(enabled = !building && !attempted && pendingEdit == null && saved(), onClick = {
                                val configuration = when {
                                    operation == NativeProjectOperation.PACK && result.packConfigurations != null -> packSelection
                                    operation == NativeProjectOperation.TEST && result.testConfigurations != null -> testSelection
                                    operation == NativeProjectOperation.ANALYZE && result.analyzeConfigurations != null -> analyzeSelection
                                    else -> selection
                                }
                                launchProjectCommand(result, configuration, operation)
                            }) { Text(operation.label) }
                        }
                        result.lastTest?.takeIf { result.canTest && it.exitCode != null }?.let { test ->
                            TextButton(enabled = !building && !attempted && pendingEdit == null && saved(),
                                onClick = { launchProjectCommand(result, null, NativeProjectOperation.TEST, test.id) }) {
                                Text("Rerun last test")
                            }
                        }
                        if (building) Text("Starting…", fontSize = 12.sp)
                        if (!saved()) Text("Save the manifest before building.", fontSize = 12.sp)
                    }
                    failure?.let { Text(it, fontSize = 12.sp) }
                }
            }
        }
    }
}

@Composable private fun PackageReadingMenu(node: FileNode, workspace: Workspace, open: () -> Boolean, close: () -> Unit) {
    val visible = open()
    val scope = rememberCoroutineScope()
    val engine = workspace.engine
    val identity = engine?.sourceWorkspaceID
    var reading by remember(engine, identity, node.path, visible) { mutableStateOf<NativePackageReading?>(null) }
    var failure by remember(engine, identity, node.path, visible) { mutableStateOf<String?>(null) }
    var restorePending by remember(engine, identity, node.path) { mutableStateOf(false) }
    var restoreAttempted by remember(engine, identity, node.path, visible) { mutableStateOf(false) }
    var restoreError by remember(engine, identity, node.path) { mutableStateOf<String?>(null) }
    LaunchedEffect(engine, identity, node.path, visible) {
        if (!open() || engine == null || identity == null) return@LaunchedEffect
        try {
            val result = engine.projectPackages(node.path, identity)
            if (workspace.engine === engine && engine.sourceWorkspaceID == identity) reading = result
        } catch (error: kotlinx.coroutines.CancellationException) {
            throw error
        } catch (error: Exception) {
            failure = error.message ?: "Could not read project packages."
        }
    }
    Box {
        DropdownMenu(expanded = visible, onDismissRequest = close) {
            Column(Modifier.width(310.dp).heightIn(max = 460.dp).verticalScroll(rememberScrollState()).padding(8.dp)) {
                Text(node.name, style = MaterialTheme.typography.titleSmall)
                val result = reading
                if (result == null) Text(failure ?: "Reading packages…", fontSize = 12.sp)
                else {
                    if (engine != null && identity != null) {
                        NativePackageCommand.entries.filter { result.commandHash(it) != null }.forEach { action ->
                            TextButton(enabled = !restorePending && !restoreAttempted, onClick = {
                                restorePending = true
                                restoreAttempted = true
                                restoreError = null
                                scope.launch {
                                    try {
                                        val id = engine.restoreProjectPackages(node.path, identity, result, action)
                                        if (workspace.engine === engine && engine.sourceWorkspaceID == identity) {
                                            workspace.terminal.id = id
                                            workspace.terminal.error = ""
                                            workspace.show("terminal")
                                            close()
                                        }
                                    } catch (error: kotlinx.coroutines.CancellationException) {
                                        throw error
                                    } catch (error: Exception) {
                                        if (workspace.engine === engine && engine.sourceWorkspaceID == identity) {
                                            restoreError = error.message ?: "Could not start the package command."
                                        }
                                    } finally {
                                        restorePending = false
                                    }
                                }
                            }) {
                                Text(if (action == NativePackageCommand.CHECK_UPDATES && result.updateReportHash != null)
                                    "Check in Terminal" else action.title)
                            }
                        }
                        restoreError?.let { Text(it, fontSize = 12.sp) }
                    }
                    if ((result.editHash != null || result.updateReportHash != null) && engine != null && identity != null && open()) {
                        PackageEditControls(node, workspace, engine, identity, result, restorePending) { close() }
                    } else {
                        PackageReadingContent(result)
                    }
                }
            }
        }
    }
}

@Composable private fun PackageEditControls(
    node: FileNode, workspace: Workspace, engine: Engine, identity: String,
    reading: NativePackageReading, restoring: Boolean, closeMenu: () -> Unit,
) {
    val scope = rememberCoroutineScope()
    var expanded by remember { mutableStateOf(false) }
    var packageName by remember { mutableStateOf("") }
    var version by remember { mutableStateOf("") }
    val versionFocus = remember { FocusRequester() }
    var focusVersion by remember { mutableStateOf(false) }
    var planning by remember { mutableStateOf(false) }
    var failure by remember { mutableStateOf<String?>(null) }
    fun writable(buffer: DocumentBuffer) = !buffer.dirty && !buffer.readOnly &&
        !buffer.resourceDeleted && !buffer.saving && buffer.state.composition == null
    var checking by remember { mutableStateOf(false) }
    var updates by remember { mutableStateOf<List<NativePackageUpdate>?>(null) }
    var reportFailure by remember { mutableStateOf<String?>(null) }
    val canPlan = reading.editHash != null && !planning && !restoring && workspace.changes.mode == null &&
        workspace.buffers[node.path]?.let(::writable) != false

    fun review(name: String, version: String?, shared: NativePackageReviewManifest? = null) {
        if (!canPlan || name.isEmpty()) return
        val target = if (shared == null) node else {
            if (reading.sharedVersions != shared.path) return
            workspace.workspaceFile(shared.path)?.takeUnless { it.dir } ?: return
        }
        if (workspace.buffers[target.path]?.let(::writable) == false) return
        val epoch = workspace.sourceNavigationEpoch
        val reviewSnapshot = workspace.changes.actionSnapshot
        val readingCurrent = {
            workspace.engine === engine && engine.sourceWorkspaceID == identity &&
                workspace.sourceNavigationEpoch == epoch
        }
        val lease = workspace.sourceAcquisitionLease(external = {
            readingCurrent() && workspace.changes.mode == null &&
                workspace.changes.actionSnapshot == reviewSnapshot
        })
        planning = true
        failure = null
        scope.launch {
            try {
                val targetReading = if (shared == null) reading else {
                    engine.projectPackages(target.path, identity).also {
                        check(lease.current(target.path) && it.editHash == shared.hash) {
                            "The shared manifest changed. Reopen Packages."
                        }
                    }
                }
                val (before, after) = engine.planPackageEdit(target.path, identity, targetReading, name, version)
                check(lease.current(target.path)) { "The source or current review changed. Open Packages again." }
                val buffer = workspace.loadBuffer(target)
                lease.retain(target.path, buffer)
                check(lease.current() && writable(buffer) && buffer.text == before && !buffer.saveGuard.isNullOrEmpty()) {
                    "The saved manifest changed or is read-only. Refresh Files and reopen Packages."
                }
                val replacement = reviewedSourceReplacement(before, after)
                    ?: error("This package change already matches the saved manifest.")
                val range = JSONObject().put("start", languagePosition(before, replacement.from))
                    .put("end", languagePosition(before, replacement.to))
                val edit = JSONObject().put("changes", JSONObject().put(languageURI(target.path),
                    JSONArray().put(JSONObject().put("range", range).put("newText", replacement.text))))
                workspace.changes.offer(
                    if (version == null) "Remove $name" else "Set $name to $version",
                    edit, mapOf(target.path to before), workspace, readingCurrent,
                )
                closeMenu()
            } catch (error: kotlinx.coroutines.CancellationException) {
                throw error
            } catch (error: Exception) {
                failure = error.message ?: "Could not prepare the package change."
            } finally {
                planning = false
            }
        }
    }

    val canRead = !restoring && workspace.buffers[node.path]?.let { !it.dirty && !it.saving } != false
    if (reading.updateReportHash != null) {
        TextButton(enabled = canRead && !checking && !planning, onClick = {
            checking = true
            updates = null
            reportFailure = null
            val epoch = workspace.sourceNavigationEpoch
            val current = {
                workspace.engine === engine && engine.sourceWorkspaceID == identity &&
                    workspace.sourceNavigationEpoch == epoch
            }
            scope.launch {
                try {
                    val result = engine.readPackageUpdates(node.path, identity, reading)
                    if (current()) updates = result
                } catch (error: kotlinx.coroutines.CancellationException) {
                    throw error
                } catch (error: Exception) {
                    if (current()) reportFailure = error.message ?: "Could not check package updates."
                } finally {
                    checking = false
                }
            }
        }) { Text("Check for package updates") }
        if (checking) Text("Checking package updates…", fontSize = 12.sp)
        reportFailure?.let { Text(it, fontSize = 12.sp) }
        if (canRead) updates?.let { report ->
            if (report.isEmpty()) Text("No package updates reported.")
            report.forEach { update ->
                Text(update.summary)
                val reviewName = update.reviewName
                if (reading.editHash != null && reviewName != null) {
                    val shared = update.reviewManifest
                    val targetAvailable = shared == null ||
                        (shared.path == reading.sharedVersions && workspace.workspaceFile(shared.path)?.dir == false &&
                            workspace.buffers[shared.path]?.let(::writable) != false)
                    val destination = shared?.let { " in ${it.path}" }.orEmpty()
                    TextButton(enabled = canPlan && !checking && targetAvailable,
                        onClick = { review(reviewName, update.latest, shared) }) {
                        Text("Review ${update.name} ${update.latest}$destination")
                    }
                }
            }
        }
    }
    if (reading.editHash != null) {
        TextButton(enabled = !planning, onClick = { expanded = !expanded }) { Text("Edit packages") }
    }
    if (expanded) {
        OutlinedTextField(packageName, { packageName = it }, label = { Text("Package name") },
            singleLine = true, enabled = !planning)
        OutlinedTextField(version, { version = it }, label = { Text("Version") },
            singleLine = true, enabled = !planning, modifier = Modifier.focusRequester(versionFocus))
        LaunchedEffect(focusVersion) {
            if (focusVersion) {
                versionFocus.requestFocus()
                focusVersion = false
            }
        }
        TextButton(enabled = canPlan && packageName.isNotBlank() && version.isNotBlank(),
            onClick = { review(packageName.trim(), version.trim()) }) { Text("Review add or update") }
        TextButton(enabled = canPlan && packageName.isNotBlank(), onClick = { review(packageName.trim(), null) }) {
            Text("Review removal")
        }
        if (!planning && !canPlan) Text("Save the manifest and close any open change review before editing packages.", fontSize = 12.sp)
    }
    if (planning) Text("Preparing package change…", fontSize = 12.sp)
    failure?.let { Text(it, fontSize = 12.sp) }
    val select: ((String) -> Unit)? = if (reading.editHash == null) null else { selected ->
        if (packageName != selected) {
            packageName = selected
            version = ""
        }
        expanded = true
        focusVersion = true
    }
    PackageReadingContent(reading, canPlan, select)
}

@Composable private fun PackageReadingContent(
    reading: NativePackageReading, canSelect: Boolean = false, select: ((String) -> Unit)? = null,
) {
    var showDeclared by remember(reading) { mutableStateOf(false) }
    var declaredLimit by remember(reading) { mutableStateOf(50) }
    var showResolved by remember(reading) { mutableStateOf(false) }
    TextButton(onClick = { showDeclared = !showDeclared }) { Text("Declared packages (${reading.declared.size})") }
    if (showDeclared) reading.declared.take(declaredLimit).forEach { declaration ->
        val details = listOfNotNull(declaration.requirement, declaration.conditions.joinToString(" · ").ifEmpty { null })
        if (select != null) {
            TextButton(enabled = canSelect, onClick = { select(declaration.name) }) { Text(declaration.name) }
            if (details.isNotEmpty()) Text(details.joinToString(" · "), fontSize = 12.sp)
        } else {
            Text((listOf(declaration.name) + details).joinToString(" · "), fontSize = 12.sp)
        }
    }
    if (showDeclared && reading.declared.size > declaredLimit) {
        TextButton(onClick = { declaredLimit += 50 }) { Text("Show more declarations") }
    }
    reading.restoreNotice?.let { Text(it, fontSize = 12.sp) }
    if (reading.restoreSource != null) {
        TextButton(onClick = { showResolved = !showResolved }) { Text("Resolved packages (${reading.restored.size})") }
        if (showResolved) ResolvedPackageReading(reading)
    }
}

@Composable private fun ResolvedPackageReading(reading: NativePackageReading) {
    var query by remember(reading) { mutableStateOf("") }
    var shown by remember(reading) { mutableStateOf(50) }
    var trail by remember(reading) { mutableStateOf<List<NativePackageID>>(emptyList()) }
    var relationshipLimit by remember(reading, trail.lastOrNull()) { mutableStateOf(50) }
    val matches = remember(reading, query) {
        val tokens = query.trim().split(Regex("\\s+")).filter { it.isNotEmpty() }
        reading.restored.keys.filter { item -> tokens.all { item.label.contains(it, ignoreCase = true) } }
    }
    OutlinedTextField(query, { query = it; shown = 50 }, label = { Text("Search packages or targets") }, singleLine = true)
    val selected = trail.lastOrNull()
    if (selected != null) {
        Text(reading.resolvedLabel(selected), style = MaterialTheme.typography.titleSmall)
        Row {
            if (trail.size > 1) TextButton(onClick = { trail = trail.dropLast(1) }) { Text("Back to package") }
            TextButton(onClick = { trail = emptyList() }) { Text("Close dependencies") }
        }
        val children = reading.restored[selected].orEmpty()
        val parents = reading.requiredBy[selected].orEmpty()
        if (children.isNotEmpty()) Text("Requires", fontSize = 12.sp)
        children.take(relationshipLimit).forEach { edge ->
            val related = edge.resolved?.takeIf { it in reading.restored }
            if (related == null) Text(listOfNotNull(edge.name, edge.requirement, "unresolved").joinToString(" · "), fontSize = 12.sp)
            else TextButton(onClick = { trail = trail.takeLast(99) + related }) {
                Text(listOfNotNull(related.label, edge.requirement?.let { "requires $it" }).joinToString(" · "))
            }
        }
        if (parents.isNotEmpty()) Text("Required by", fontSize = 12.sp)
        parents.take(relationshipLimit).forEach { parent ->
            TextButton(onClick = { trail = trail.takeLast(99) + parent }) { Text(reading.resolvedLabel(parent)) }
        }
        if (maxOf(children.size, parents.size) > relationshipLimit) {
            TextButton(onClick = { relationshipLimit += 50 }) { Text("Show more dependencies") }
        }
    }
    if (matches.isEmpty()) Text("No matching resolved packages.", fontSize = 12.sp)
    matches.take(shown).forEach { item ->
        TextButton(onClick = { trail = listOf(item) }) { Text(reading.resolvedLabel(item)) }
    }
    if (matches.size > shown) TextButton(onClick = { shown += 50 }) { Text("Show more packages") }
}
</ui:copy>

## Measure the rail from the retained Compose editor

Keep the loaded-module inventory in the debugger popover. Page through the
adapter report there and allow copying module and symbol paths.

BasicTextField reports its real text layout after readable content exists. We use that result and the existing scroll state to position one action per visible logical line, ignoring wrapped continuation rows. A ⋯ popover holds a grid of debug controls instead of stacking icons over later lines. Paused highlighting is an output transformation and values float beside the rail; neither changes the TextFieldState, selection or undo. Source changes hide positional observations until the run and displayed source agree.

A successful gutter launch leaves the detail popover closed: the clicked line already supplied the target. Open details only when preparation needs a choice or reports a refusal; inspection controls remain explicitly available beside the line.

The existing paused-line inspector also pages reported threads in groups of 64.
Its buttons carry the captured thread reading rather than a mutable row index;
the controller checks that identity again before selection. Optional reads and
adapter refusals remain inside this floating surface and leave the paused stack
and code untouched. No thread control adds a permanent rail column or changes a
line's gutter anchor. Native physical and assistive-technology acceptance remain
separate from the controller witnesses.

The same launch slot opens session details while a debugger is active or retains
an outcome. Its callback rechecks that state instead of attempting another launch.
This keeps Stop and the thread/frame picker reachable when a reported stop has
no mapped source line or a provider capability failed. The slot remains anchored
to its original line and uses the existing overflow behavior.

Recorded fence body lines offer accessible breakpoint actions in the same
floating gutter. Their controls use the card's immutable source positions and
the usual overflow grid when a live pause adds more actions to that line.
The next populated row includes both recorded breakpoint and patch actions.
Run shares the same opening line with Debug. Its terminal opens in a floating
reading, so output does not insert rows into recorded source or move other actions.
Declared patch comparisons use that gutter's measured slots and floating menu.
The menu owns the request until dismissed, so a reply cannot open a closed menu
or take over another line's comparison.
Wrapped continuations have no independent action row, and close source lines
retain separate hit targets even when their vertical spacing is below 18 dp.
Use the measured slot for tap and accessibility bounds. Compose's default
expanded touch region otherwise overlaps neighboring anchors and can remove
the intermediate action from the accessibility tree.

The pause line supplies the same stepping buttons to the rail and its overflow grid. The down arrow follows the source, while the vertical bar gives the two frame transitions a shared boundary.

Build each visible line’s actions once. Use the resulting stacks to cap width
and find the next occupied line. Both the drag gesture and accessibility
adjustment use the current cap as the viewport and available actions change.

Run joins the same line action stack and overflow grid. When discovery needs a
choice, the line's existing floating panel shows Run profiles. A later gesture
or edit retires the pending panel so it cannot open against a different source.

A breakpoint in a test-only language can open the same stopped-frame inspector
as a standalone debugger. Offer standalone launch and profile actions only
where the current source metadata identifies a standalone program. A launch
for a different file block cannot enable those actions on the inspected line.

Run to Cursor reads the authored selection when invoked from the existing debugger popover. It sends that line through the same captured-source and stopped-session checks as the positional controls.

Smart Step Into requests the adapter’s calls for the selected stopped frame. Each item in the existing debugger popover carries the identity of its call list. New pauses, thread or frame selections, and execution movement retire that list.

The debugger popover keeps each function name with its condition and hit condition. It offers each option when the adapter advertises support and carries the acknowledged configuration into Restart. It publishes names after a matching receipt and leaves earlier names readable if the adapter refuses the replacement.

Exception details are a separate read from the owning stopped thread. The popover keeps the readable stack while the request is pending, and changing the pause retires its receipt.

Variable editing uses the writable container carried by a visible value row. Expression assignment takes the target and new value directly from the debugger popover and sends them only for the selected paused frame. The debugger sends the edit for the current paused frame, and the adapter’s subsequent observation supplies the refreshed values.

The Android rail verifies completed compiler reports in the background for the
current clean source revision. The marker opens the existing Problems
popover. It shares the line's overflow menu with debugger, test and coverage
actions, so a new marker does not move the next line.

<ui:copy id="simple-android-debug-rail">
fun debugLineOffset(source: String, line: Int): Int? {
    if (line < 0) return null
    var offset = 0
    repeat(line) { val next = source.indexOf('\n', offset); if (next < 0) return null; offset = next + 1 }
    return offset
}
// The tooltip floats over the document; its anchor keeps the icon's slot.
@OptIn(ExperimentalMaterial3Api::class)
@Composable private fun GutterHint(label: String, modifier: Modifier = Modifier, content: @Composable () -> Unit) {
    TooltipBox(modifier = modifier, positionProvider = TooltipDefaults.rememberPlainTooltipPositionProvider(), tooltip = { PlainTooltip { Text(label) } }, state = rememberTooltipState(), content = content)
}
@Composable private fun GutterRailIcon(glyph: String, description: String, height: Dp, onClick: () -> Unit) {
    val native = LocalViewConfiguration.current
    val bounded = remember(native) {
        object : ViewConfiguration by native {
            override val minimumTouchTargetSize = DpSize(0.dp, 0.dp)
        }
    }
    CompositionLocalProvider(LocalViewConfiguration provides bounded) {
        Text(glyph, fontSize = 13.sp, modifier = Modifier.width(22.dp).height(height).clickable(onClick = onClick)
            .semantics { contentDescription = description })
    }
}
private class ConstructionDisclosure(val line: Int) {
    var receipt by mutableStateOf<RecordedConstructionReceipt?>(null)
    var error by mutableStateOf<String?>(null)
}

@Composable private fun RecordedConstructionComparison(receipt: RecordedConstructionReceipt) {
    var expanded by remember(receipt) { mutableStateOf(receipt.changes.singleOrNull()?.path) }
    Text("${receipt.document} · ${receipt.operation}", fontSize = 12.sp)
    receipt.changes.forEach { change ->
        TextButton(onClick = { expanded = change.path.takeUnless { expanded == it } }) { Text(change.path) }
        if (expanded == change.path) {
            RecordedConstructionSide("Before", change.before)
            RecordedConstructionSide("After", change.after)
        }
    }
}

@Composable private fun RecordedConstructionSide(label: String, value: RecordedConstructionValue?) {
    Text(label, style = MaterialTheme.typography.labelMedium)
    if (value == null) {
        Text("Absent", fontSize = 12.sp)
        return
    }
    val executable = if (value.executable) " · executable" else ""
    Text("${value.kind} · ${value.bytes} bytes$executable", fontSize = 12.sp)
    val preview = when {
        value.text == "" -> "Empty"
        value.text != null -> value.text
        value.status == "non_utf8" -> "Text unavailable (non-UTF-8)"
        else -> "Text preview exceeds the limit"
    }
    Text(preview, fontSize = 12.sp, fontFamily = FontFamily.Monospace)
}

@OptIn(ExperimentalLayoutApi::class)
private data class BuildGutterProjection(
    val reports: List<NativeBuildDiagnostic>,
    val revision: Long,
    val lines: Map<Int, List<NativeBuildDiagnostic>>,
)

@Composable private fun NativeDebugRail(
    buffer: DocumentBuffer, debug: NativeDebugger, layout: TextLayoutResult?, scroll: ScrollState,
    replacements: List<EditorReplacement>,
    recorded: AgentFenceReading?, reviewPatch: ((Int) -> Unit)?, recordedRun: RecordedRunActions?,
    recordedConstruction: RecordedConstructionReader?,
    patchCommentEngine: Engine?,
    showRunTerminal: ((String) -> Unit)?,
    buildWorkspace: Workspace?,
) {
    val density = LocalDensity.current
    val scope = rememberCoroutineScope()
    var overflow by remember(buffer) { mutableStateOf<Int?>(null) }
    var railWidth by remember(buffer) { mutableStateOf(24f) }
    var opened by remember(buffer) { mutableStateOf<Int?>(null) }
    var gitOpened by remember(buffer, buffer.gitComparison) { mutableStateOf<Int?>(null) }
    var commentOpened by remember(buffer, recorded?.source) { mutableStateOf<Int?>(null) }
    var runOpened by remember(buffer) { mutableStateOf<Int?>(null) }
    var runProfilesOpened by remember(buffer, buffer.sourceRevision) { mutableStateOf<Int?>(null) }
    var runRequest by remember(buffer) { mutableLongStateOf(0) }
    var construction by remember(buffer, recordedConstruction) { mutableStateOf<ConstructionDisclosure?>(null) }
    var expressionDraft by remember(buffer) { mutableStateOf(TextFieldValue("")) }
    val expression = expressionDraft.text
    var expressionAssignment by remember(buffer, debug.sessionID) { mutableStateOf<String?>(null) }
    var condition by remember(buffer) { mutableStateOf("") }
    var functionName by remember(buffer, debug.sessionID) { mutableStateOf("") }
    var functionCondition by remember(buffer, debug.sessionID) { mutableStateOf("") }
    var functionHit by remember(buffer, debug.sessionID) { mutableStateOf("") }
    val source = buffer.text
    val starts = buffer.inlineMarkup.takeIf { it.source == source }?.lineStarts
    val debugContext = buffer.inlineMarkup.takeIf { it.source == source }?.debug
    val ownsInspection = debug.hasInspection && (recorded == null || debug.owner == buffer.file.path)
    suspend fun launch(line: Int) {
        if (recorded == null) debug.prepare(buffer, line) else debug.prepareRecordedFence(buffer, recorded, line)
    }
    val display = editorDisplay(source, replacements)
    val coverageLines=buffer.coverageRows().associateBy {it.line}
    val specificationLines = buffer.currentSpecificationPassages.groupBy { it.first }
    val testLines=buffer.sourceTestRows().map {it.first}.toSet()
    val git = buffer.gitComparison?.takeIf { it.path == buffer.file.path && !buffer.resourceDeleted }
    val revision = buffer.sourceRevision
    val computed by produceState<Triple<EditorGitComparison, Long, Map<Int, GitChangedLine>?>?>(null, git, source, revision) {
        if (git != null) {
            kotlinx.coroutines.delay(100)
            val rows = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { editorGitLines(git.before, source) }
            if (buffer.gitComparison === git && buffer.text == source && buffer.sourceRevision == revision) value = Triple(git, revision, rows)
        }
    }
    val path = buffer.file.path
    fun savedSourceCurrent() = buildWorkspace?.buffers?.get(path) === buffer &&
        buffer.file.path == path && !buffer.dirty && !buffer.saving && !buffer.resourceDeleted &&
        !buffer.isUntitledDraft && buffer.sourceRevision == revision && buffer.text == source
    val buildReports = if (savedSourceCurrent()) buildWorkspace?.completedBuildProblems.orEmpty() else emptyList()
    val buildProjection by produceState<BuildGutterProjection?>(
        null, buildReports, buffer, path, revision,
    ) {
        if (buildReports.isEmpty()) return@produceState
        val rows = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) {
            buildDiagnosticGutterRows(path, source, buildReports)
        }
        if (savedSourceCurrent()) value = BuildGutterProjection(buildReports, revision, rows)
    }
    val buildLines = buildProjection?.takeIf {
        it.reports == buildReports && it.revision == revision && savedSourceCurrent()
    }?.lines.orEmpty()
    val gitRows = computed?.takeIf { it.first === git && it.second == revision }?.third
    val breakpointLines = if (recorded == null) emptySet() else debugContext?.code?.keys.orEmpty()
    val patchLines = if (reviewPatch == null) emptySet() else debugContext?.recordedPatches.orEmpty()
    val commentLines = if (recorded?.side == "assistant" && recorded.current() && patchCommentEngine != null) debugContext?.recordedPatchLines.orEmpty() else emptyMap()
    val constructionLines = if (recordedConstruction == null) emptySet() else debugContext?.declaredPatches.orEmpty()
    val launchLines = debugContext?.launch.orEmpty()
    val runOnlyLines = debugContext?.runOnly.orEmpty()
    val equationLines = if (buffer.inlineMarkup.source == source) buffer.inlineMarkup.equations.map { it.line }.toSet() else emptySet()
    val paused = if (debug.positionSourceMatches(buffer)) debug.line(buffer.file.path) else null
    val elementLines = if (recorded == null && buffer.canAuthorElements) {
        buffer.elementLines?.takeIf { it.first == revision }?.second.orEmpty()
    } else emptySet()
    LaunchedEffect(buffer.base) { buffer.refreshReceipts() }
    BoxWithConstraints(Modifier.fillMaxHeight()) {
        val height = with(density) { maxHeight.toPx() }
        val rows = buildList {
            if (layout == null || layout.layoutInput.text.text != display) return@buildList
            fun sourceLineAt(visual: Int): Int? {
                val displayStart = layout.getLineStart(visual)
                val offset = editorSourceOffset(displayStart, replacements)
                if (displayStart != editorDisplayOffset(offset, replacements) || offset > 0 && source.getOrNull(offset - 1) != '\n') return null
                return starts?.let { inlineLineAt(offset, it) } ?: source.take(offset).count { it == '\n' }
            }
            val first = layout.getLineForVerticalPosition(scroll.value.toFloat())
            val last = layout.getLineForVerticalPosition(scroll.value + height)
            for (visual in first..last) {
                val line = sourceLineAt(visual) ?: continue
                val top = layout.getLineTop(visual) - scroll.value + with(density) { 8.dp.toPx() }
                if (top < 0 || top > height) continue
                val held = debug.breakpointRows(buffer).firstOrNull { it.optInt("line", -1) == line }
                val actions = mutableListOf<Triple<String, String, () -> Unit>>()
                if (line in elementLines) actions.add(Triple("✎", "Edit element", {
                    buffer.openElementForm(line, with(density) { top.toDp().value })
                }))
                if (line in breakpointLines) {
                    actions.add(Triple(if (held == null) "○" else if (held.opt("enabled") == false) "◌" else "●", if (held == null) "Set breakpoint" else if (held.opt("enabled") == false) "Remove disabled breakpoint" else "Remove breakpoint", { debug.toggle(buffer, line) }))
                }
                if (reviewPatch != null && line in patchLines) {
                    actions.add(Triple("±", "Review recorded patch", { reviewPatch(line) }))
                }
                if (recordedConstruction != null && line in constructionLines) {
                    actions.add(Triple("≋", "Review construction patch", {
                        if (recordedConstruction.current(line)) {
                            val pending = ConstructionDisclosure(line)
                            construction = pending
                            scope.launch {
                                fun stillOpen() = construction === pending
                                try {
                                    pending.receipt = recordedConstruction.read(line, ::stillOpen)
                                } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
                                catch (failure: Exception) {
                                    if (stillOpen() && recordedConstruction.current(line)) {
                                        pending.error = failure.message ?: "The captured construction is unavailable."
                                    }
                                }
                            }
                        }
                    }))
                }
                specificationLines[line]?.firstOrNull()?.let { passage ->
                    val glyph = when (passage.status) { "uncovered" -> "!"; "unknown" -> "?"; else -> "✓" }
                    actions.add(Triple(glyph, "Inspect specification evidence, ${passage.status}", {
                        if (buffer.sourceRevision == revision && buffer.currentSpecificationPassages.any { it.key == passage.key }) {
                            buffer.specificationInspection = SpecificationInspectionRequest(passage.key.entry, revision)
                        }
                    }))
                }
                coverageLines[line]?.let {row->actions.add(Triple(if(row.state=="covered")"●" else if(row.state=="uncovered")"○" else "◐","Coverage ${row.state} · ${row.count?.let {"count $it"} ?: "count unavailable"} · ${row.origins.size} measured location(s)",{buffer.inspectCoverage?.invoke(line)}))}
                buildLines[line]?.firstOrNull()?.let { report ->
                    actions.add(Triple("!", "Build ${report.severity} ${report.code}: ${report.message}", {
                        if (savedSourceCurrent() && buildWorkspace != null && report in buildWorkspace.completedBuildProblems) {
                            buildWorkspace.showProblems = true
                        }
                    }))
                }
                if(line in testLines)actions.add(Triple("▷","Inspect source tests",{buffer.inspectTests?.invoke(line)}))
                val run = recordedRun?.result?.takeIf { it.line == line }
                if (recordedRun != null && line in launchLines) {
                    actions.add(Triple(if (run == null) "▶" else "▤", if (run == null) "Run" else "Run output", {
                        runOpened = line
                        if (run == null) recordedRun.start(line)
                    }))
                }
                if (recorded == null && showRunTerminal != null && (line in launchLines || line in runOnlyLines)) {
                    actions.add(Triple("▶", "Run", {
                        val request = ++runRequest
                        scope.launch {
                            var launched = false
                            debug.prepare(buffer, line, run = { id ->
                                launched = true
                                showRunTerminal(id)
                            })
                            if (!launched && request == runRequest && buffer.sourceRevision == revision) {
                                opened = null
                                runProfilesOpened = line
                            }
                        }
                    }))
                }
                if (line in launchLines) actions.add(Triple(if(ownsInspection)"◎" else "▷",if(ownsInspection)"Inspect debugger" else "Debug", {
                    if(ownsInspection)opened=line
                    else scope.launch { launch(line); opened = if (debug.active) null else line }
                }))
                if (line in commentLines) actions.add(Triple("◫", "Comment on patch line", { commentOpened = line }))
                if (git != null && (line == 0 || gitRows?.containsKey(line) == true)) {
                    actions.add(Triple("±", "Inspect Git comparison", { gitOpened = line }))
                }
                if (line in equationLines) actions.add(Triple("ƒ", "Edit equation", { opened = line }))
                if (buffer.receiptsOn(line).isNotEmpty()) actions.add(Triple("▤", "Recorded output", { opened = line }))
                if (line == paused) {
                    actions.add(Triple("▷", "Continue", { debug.step("continue") }))
                    actions.add(Triple("↓", "Step over", { debug.step("over") }))
                    actions.add(Triple("⇥", "Step in", { debug.step("in") }))
                    actions.add(Triple("↤", "Step out", { debug.step("out") }))
                    actions.add(Triple("■", if (debug.attachReading == null) "Stop" else "Detach", { debug.stop() })); actions.add(Triple("◎", "Inspect", { opened = line }))
                }
                if (actions.isNotEmpty()) add(Triple(line, top, actions))
            }
        }
        val maximum = minOf(220f, 24f + ((rows.maxOfOrNull { it.third.size } ?: 1) - 1) * 22f)
        val width = railWidth.coerceAtMost(maximum)
        Box(Modifier.width((width + 6).dp).fillMaxHeight()) {
            Box(Modifier.width(6.dp).fillMaxHeight().resizeGrip(horizontal = true) { amount ->
                railWidth = (railWidth.coerceAtMost(maximum) - amount.x / density.density).coerceIn(24f, maximum)
            }.semantics {
                contentDescription = "Resize right gutter"
                progressBarRangeInfo = ProgressBarRangeInfo(width, 24f..maximum)
                setProgress { value -> railWidth = value.coerceIn(24f, maximum); true }
            })
            Box(Modifier.align(Alignment.CenterEnd).width(width.dp).fillMaxHeight().background(MaterialTheme.colorScheme.surfaceContainer))

            rows.forEachIndexed { index, (line, top, actions) ->
                val columns = 1
                // Only another populated action row limits wrapping; prose leaves room.
                val room = (rows.getOrNull(index + 1)?.second ?: height) - top
                val capacity = maxOf(1, (room / with(density) { 20.dp.toPx() }).toInt()) * columns
                val visible = if (actions.size <= capacity) actions.size else (capacity - 1).coerceAtLeast(0)
                val hitHeight = with(density) { room.toDp().coerceIn(1.dp, 18.dp) }
                Box(Modifier.offset { IntOffset(6.dp.roundToPx(), top.toInt()) }) {
                    actions.take(visible).forEachIndexed { index, (glyph, label, run) ->
                        GutterHint(label, Modifier.offset((index % columns * 22).dp, (index / columns * 20).dp)) {
                            GutterRailIcon(glyph, "$label on line ${line + 1}", hitHeight, run)
                        }
                    }
                    if (visible < actions.size) Box(Modifier.offset((visible % columns * 22).dp, (visible / columns * 20).dp)) {
                        GutterHint("More line actions") { GutterRailIcon("⋯", "More gutter icons on line ${line + 1}", hitHeight) { overflow = line } }
                        DropdownMenu(expanded = overflow == line, onDismissRequest = { overflow = null }) {
                            Column(Modifier.padding(4.dp)) {
                                actions.drop(visible).chunked(4).forEach { row -> Row { row.forEach { (glyph, label, run) ->
                                    GutterHint(label) { Text(glyph, modifier = Modifier.size(24.dp).clickable { overflow = null; run() }.semantics { contentDescription = label }) }
                                } } }
                            }
                        }
                    }
                    val patchOpening = commentLines[line]
                    if (patchOpening != null && recorded != null && patchCommentEngine != null) {
                        DropdownMenu(expanded = commentOpened == line, onDismissRequest = { commentOpened = null },
                            modifier = Modifier.width(330.dp).heightIn(max = 420.dp)) {
                            RecordedPatchComment(patchCommentEngine, buffer, recorded, line, patchOpening)
                        }
                    }
                    if (git != null) DropdownMenu(expanded = gitOpened == line, onDismissRequest = { gitOpened = null },
                        modifier = Modifier.width(320.dp).heightIn(max = 380.dp)) {
                        Column(Modifier.padding(10.dp)) {
                            if (gitRows == null) Text("Line comparison is loading or exceeds the editor limit.", fontSize = 12.sp)
                            GitComparisonLine(buffer, git, gitRows?.get(line))
                        }
                    }
                    val reading = construction?.takeIf { it.line == line && recordedConstruction?.current(line) == true }
                    if (recordedConstruction != null && line in constructionLines) {
                        DropdownMenu(
                            expanded = reading != null, onDismissRequest = { construction = null },
                            modifier = Modifier.width(300.dp).heightIn(max = 360.dp),
                        ) {
                            if (reading != null) Column(Modifier.padding(8.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                                Text("Recorded construction patch", style = MaterialTheme.typography.titleSmall)
                                val comparison = reading.receipt
                                val error = reading.error
                                when {
                                    comparison != null -> RecordedConstructionComparison(comparison)
                                    error != null -> Text(error, color = MaterialTheme.colorScheme.error)
                                    else -> Text("Reading the captured construction…")
                                }
                            }
                        }
                    }
                    if (recordedRun != null && line in launchLines) {
                        val run = recordedRun.result?.takeIf { it.line == line }
                        DropdownMenu(expanded = runOpened == line, onDismissRequest = { runOpened = null }) {
                            Column(Modifier.width(300.dp).padding(8.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                                Text("Run on line ${line + 1}", fontSize = 12.sp)
                                Text(run?.terminal?.status ?: if (run?.notice.isNullOrEmpty()) "Starting…" else "Run unavailable")
                                if (run != null) {
                                    if (run.notice.isNotBlank()) Text(run.notice, fontSize = 12.sp)
                                    NativeInlineTerminal(run.output, Modifier.fillMaxWidth().height(140.dp))
                                    if (run.terminal != null && run.notice.isNotBlank()) {
                                        WithDisabledReason(if (run.reading) "Wait for the current reading to load." else null) { available -> TextButton(enabled = available, onClick = { recordedRun.refresh(run) }) { Text("Refresh run output") } }
                                    }
                                    if (!run.busy && !run.reading) {
                                        TextButton(onClick = { recordedRun.start(line) }) { Text("Run again") }
                                    }
                                }
                            }
                        }
                    }
                    val runOnly = runProfilesOpened == line
                    DropdownMenu(expanded = opened == line || runOnly, onDismissRequest = {
                        opened = null
                        runProfilesOpened = null
                    }) {
                        Column(Modifier.width(300.dp).heightIn(max = 460.dp).verticalScroll(rememberScrollState()).padding(8.dp)) {
                            var launchFilter by remember(opened, runProfilesOpened) { mutableStateOf("") }
                            val runChoices = debug.commandProfiles.takeIf { showRunTerminal != null && debug.owner == buffer.file.path }.orEmpty()
                            val filteredRuns = runChoices.filter { launchProfileMatches(it, launchFilter) }
                            if (runOnly && showRunTerminal != null) {
                                Text("Run profiles", style = MaterialTheme.typography.titleSmall)
                                if (runChoices.size > 1) LaunchProfileSearch(launchFilter) { launchFilter = it }
                                if (runChoices.isNotEmpty() && filteredRuns.isEmpty()) Text("No matching profiles.", fontSize = 12.sp)
                                NativeRunProfiles(buffer, debug, filteredRuns) { id -> runProfilesOpened = null; showRunTerminal(id) }
                                if (debug.message.isNotBlank()) Text(debug.message, fontSize = 12.sp)
                                debug.catalogNotices.forEach { Text(it, fontSize = 12.sp) }
                                return@Column
                            }
                            var variableInspection by remember(debug,line){mutableStateOf<String?>(null)}
                            DisposableEffect(debug,line,opened==line){val token=if(opened==line)debug.variableTree.open() else null;variableInspection=token;onDispose{token?.let{debug.variableTree.close(it)}}}
                            var adapterInspection by remember(debug,line){mutableStateOf<String?>(null)}
                            DisposableEffect(debug,line,opened==line){val token=if(opened==line)debug.adapterSources.open() else null;adapterInspection=token;onDispose{token?.let{debug.adapterSources.close(it)}}}
                            Text("Line ${line + 1} · ${debug.status}", fontSize = 12.sp)
                            if (buffer.inlineMarkup.source == buffer.text) buffer.inlineMarkup.equations.filter { it.line == line }.take(4).forEach { equation ->
                                key(buffer.text, equation.from) {
                                    var draft by remember { mutableStateOf(equation.body) }
                                    NativeMathView(draft, Modifier.fillMaxWidth().height(120.dp))
                                    WithDisabledReason(if (buffer.readOnly) "This source is read-only." else null) { available -> OutlinedTextField(draft, { draft = it }, label = { Text("LaTeX") }, enabled = available) }
                                    WithDisabledReason(if (buffer.readOnly) "This source is read-only." else if (draft == equation.body) "Edit the equation before applying it." else null) { available -> TextButton(enabled = available, onClick = {
                                        buffer.applySourceEdits(listOf(NativeSourceEdit(equation.from, equation.to, draft)), buffer.inlineMarkup.source)
                                    }) { Text("Apply equation") } }
                                }
                            }
                            if (buffer.inlineMarkup.source == buffer.text && (buffer.inlineMarkup.cells.count { it.line == line } > 32 || buffer.inlineMarkup.equations.count { it.line == line } > 4)) Text("More items remain editable in source.", fontSize = 12.sp)
                            if (buffer.inlineMarkup.source == buffer.text) buffer.inlineMarkup.cells.filter { it.line == line }.take(32).forEach { cell ->
                                key(buffer.text, cell.from) {
                                    var draft by remember { mutableStateOf(cell.value) }
                                    var error by remember { mutableStateOf("") }
                                    WithDisabledReason(if (buffer.readOnly) "This source is read-only." else null) { available -> OutlinedTextField(draft, { draft = it }, label = { Text("Column ${cell.column + 1}") }, enabled = available) }
                                    WithDisabledReason(if (buffer.readOnly) "This source is read-only." else if (draft == cell.value) "Edit the cell before applying it." else null) { available -> TextButton(enabled = available, onClick = {
                                        if (!buffer.applySourceEdits(listOf(NativeSourceEdit(cell.from, cell.to, inlineCellText(draft, cell.format, cell.delimiter))), buffer.inlineMarkup.source)) error = "Table changed. Reopen this row and try again."
                                    }) { Text("Apply cell") } }
                                    if (error.isNotEmpty()) Text(error, fontSize = 12.sp)
                                }
                            }
                            buffer.receiptsOn(line).forEach { receipt ->
                                Text("Recorded output · " + receipt.optString("status", "unrecorded"), fontSize = 12.sp)
                                Text(receipt.optString("command"), fontFamily = FontFamily.Monospace, fontSize = 12.sp)
                                val transcript = receipt.optJSONArray("transcript") ?: org.json.JSONArray()
                                val output = if (receipt.has("recorded_output")) receipt.optString("recorded_output") else (0 until transcript.length()).map { transcript.getJSONObject(it) }.filter { it.optString("kind") in listOf("out", "err") }.joinToString("") { it.optString("data") }
                                NativeInlineTerminal(output.take(50_000), Modifier.fillMaxWidth().height(180.dp))
                                if (output.length > 50_000) Text("Output truncated in this control.", fontSize = 11.sp)
                            }
                            if (buffer.receiptNotice.isNotEmpty()) Text(buffer.receiptNotice, fontSize = 12.sp)
                            if (buffer.receiptsOn(line).isNotEmpty()) TextButton(onClick = { scope.launch { buffer.refreshReceipts() } }) { Text("↻ Refresh recorded output") }
                            val launchesHere = debugContext?.launch?.containsKey(line) == true
                            val codeHere = debugContext?.code?.containsKey(line) == true
                            val standaloneHere = launchesHere ||
                                (recorded == null && debugContext?.canLaunchStandaloneAt(line) == true)
                            if (launchesHere || codeHere) {
                            if(debug.owner.isNotEmpty())Text("Debugger · ${debug.owner} · ${debug.status}",fontSize=12.sp)
                            if(debug.breakpointNotice(buffer).isNotEmpty())Text(debug.breakpointNotice(buffer),fontSize=12.sp)
                            var retainedPage by remember(buffer.debugIdentity){mutableStateOf(0)}
                            val retained=debug.breakpointReadingPage(buffer,retainedPage)
                            if(retained.total>0){Text("Retained breakpoint intentions · ${retained.total}",fontSize=12.sp);Text("Readonly source wishes; they do not authorize changed-source coordinates. Earlier history retains the latest 32 snapshot groups in memory.",fontSize=11.sp)
                                if(retained.total>64)Row{WithDisabledReason(if (retained.page <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={retainedPage=retained.page-1}){Text("Previous intentions")} };Text("${retained.page+1} / ${(retained.total+63)/64}",fontSize=11.sp);WithDisabledReason(if ((retained.page+1)*64 >= retained.total) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={retainedPage=retained.page+1}){Text("Next intentions")} }}
                                retained.rows.forEach{row->androidx.compose.foundation.text.selection.SelectionContainer{Text("${if(row.historical)"Earlier" else "Retained"} source ${row.path} · ${row.hash?.take(8) ?: "hash unconfirmed"} · line ${row.line+1}"+(row.condition?.let{" if $it"} ?: "")+(row.hitCondition?.let{" · hit $it"} ?: "")+(row.logMessage?.let{" · log $it"} ?: ""),fontSize=12.sp)}}
                            }
                            debug.breakpointModel.intents[buffer.debugIdentity]?.let{intent->if(intent.source.text!=buffer.text||intent.source.path!=buffer.file.path){WithDisabledReason(if (debug.active) "Stop the current debugger session first." else null) { available -> TextButton(enabled = available,onClick={debug.discardBreakpointIntentions(buffer)}){Text("Archive earlier intentions")} }}}
                            if (buffer.dirty) Text("Save edited text before launching. Values belong to the source that ran.", fontSize = 12.sp)
                            val exceptionChoices = debug.exceptionFilterChoices
                            if (exceptionChoices.isNotEmpty()) {
                                Text("Break on exceptions", fontSize = 12.sp)
                                exceptionChoices.forEach { (id, label) ->
                                    val active = debug.exceptionConditions[id]
                                    Row(verticalAlignment = Alignment.CenterVertically) {
                                        Checkbox(checked = debug.activeExceptionFilters?.contains(id) == true,
                                            modifier = Modifier.semantics { contentDescription = label },
                                            enabled = !debug.exceptionFiltersPending && active == null,
                                            onCheckedChange = { debug.toggleExceptionFilter(id) })
                                        Text(label, fontSize = 12.sp)
                                    }
                                    if (debug.supportsExceptionConditions) {
                                        var expanded by remember(debug.sessionID, id) { mutableStateOf(false) }
                                        TextButton(onClick = { expanded = !expanded }) {
                                            Text(if (active != null) "$label · conditional" else "Add $label condition")
                                        }
                                        if (expanded) {
                                            var draft by remember(debug.sessionID, id, active) { mutableStateOf(active.orEmpty()) }
                                            OutlinedTextField(draft, { draft = it.take(4096) },
                                                label = { Text("$label condition") }, singleLine = true,
                                                enabled = !debug.exceptionFiltersPending)
                                            Row {
                                                TextButton(enabled = !debug.exceptionFiltersPending && draft.isNotBlank(),
                                                    onClick = { debug.setExceptionCondition(id, draft) }) { Text("Apply condition") }
                                                if (active != null) TextButton(enabled = !debug.exceptionFiltersPending,
                                                    onClick = { debug.setExceptionCondition(id, "") }) { Text("Remove condition") }
                                            }
                                        }
                                    }
                                }
                                if (debug.exceptionFilterNotice.isNotEmpty()) Text(debug.exceptionFilterNotice, fontSize = 12.sp)
                            }
                            if (debug.supportsModules) {
                                TextButton(enabled = !debug.modulesPending, onClick = { debug.readModules() }) {
                                    Text(if (debug.modulesPending) "Reading modules…" else if (debug.moduleInventory == null) "Loaded modules" else "Refresh modules")
                                }
                                if (debug.modulesNotice.isNotEmpty()) Text(debug.modulesNotice, fontSize = 12.sp)
                                debug.moduleInventory?.let { inventory ->
                                    var page by remember(debug.sessionID) { mutableStateOf(0) }
                                    val lastPage = (inventory.modules.size - 1).coerceAtLeast(0) / 32
                                    val current = page.coerceIn(0, lastPage)
                                    Text("${inventory.modules.size} modules · " +
                                        (if (inventory.snapshot) "adapter snapshot" else "adapter events") +
                                        (if (inventory.truncated) " · truncated" else ""), fontSize = 12.sp)
                                    if (lastPage > 0) Row {
                                        TextButton(enabled = current > 0, onClick = { page = current - 1 }) { Text("Previous") }
                                        Text("${current + 1} / ${lastPage + 1}", fontSize = 12.sp)
                                        TextButton(enabled = current < lastPage, onClick = { page = current + 1 }) { Text("Next") }
                                    }
                                    androidx.compose.foundation.text.selection.SelectionContainer {
                                        Column {
                                            inventory.modules.drop(current * 32).take(32).forEach { module ->
                                                Text((listOf(module.name) + module.details).joinToString(" · "), fontSize = 12.sp)
                                            }
                                        }
                                    }
                                }
                            }
                            if (debug.canReadDisassembly) {
                                TextButton(enabled = !debug.disassemblyPending, onClick = { debug.readDisassembly() }) {
                                    Text(if (debug.disassemblyPending) "Reading instructions…" else "Read disassembly")
                                }
                                if (debug.disassemblyNotice.isNotEmpty()) Text(debug.disassemblyNotice, fontSize = 12.sp)
                                debug.disassembly?.let { rows ->
                                    if (rows.isEmpty()) Text("No instructions reported.", fontSize = 12.sp)
                                    else androidx.compose.foundation.text.selection.SelectionContainer {
                                        Text(rows.joinToString("\n"), fontSize = 12.sp,
                                            fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace)
                                    }
                                }
                            }
                            if (debug.canReadException) {
                                TextButton(enabled = !debug.exceptionPending, onClick = { debug.readExceptionDetails() }) {
                                    Text(if (debug.exceptionPending) "Reading exception…" else "Read exception details")
                                }
                                if (debug.exceptionNotice.isNotBlank()) Text(debug.exceptionNotice, fontSize = 12.sp)
                                debug.exceptionDetails?.let { details ->
                                    androidx.compose.foundation.text.selection.SelectionContainer {
                                        Column {
                                            Text(details.title, fontWeight = FontWeight.Bold)
                                            details.message?.let { Text(it, fontSize = 12.sp) }
                                            Text("Break mode ${details.mode}", fontSize = 12.sp)
                                            details.stack?.let { Text(it, fontFamily = FontFamily.Monospace, fontSize = 12.sp) }
                                        }
                                    }
                                }
                            }
                            FlowRow(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                                if (standaloneHere) WithDisabledReason(if (debug.active) "Stop the current debugger session first." else if (buffer.dirty) "Save the current source before launching." else if (buffer.saving) "Wait for this source to finish saving." else null) { available -> TextButton(enabled = available, onClick = { scope.launch { launch(line) } }) { Text("▷ Debug") } }
                                if (recorded == null && standaloneHere) WithDisabledReason(if (debug.active) "Stop the current debugger session first." else if (buffer.dirty) "Save the current source before launching." else if (buffer.saving) "Wait for this source to finish saving." else null) { available -> TextButton(enabled = available,onClick={scope.launch{debug.prepare(buffer,line,chooseProfile=true)}}){Text("Launch profiles…")} }
                                if (codeHere) TextButton(onClick = { debug.toggle(buffer, line) }) { Text("● Breakpoint") }
                                if (debug.status == "paused") {
                                    listOf("Continue" to "continue", "Step over" to "over", "Step in" to "in", "Step out" to "out").forEach { (label, how) -> TextButton(onClick = { debug.step(how) }) { Text(label) } }
                                    if (debug.capabilities.optBoolean("step_in_targets")) {
                                        TextButton(enabled = debug.canSmartStep && !debug.smartStepPending,
                                            onClick = { debug.readSmartStep() }) {
                                            Text(if (debug.smartStepPending) "Reading calls…" else "Smart Step Into")
                                        }
                                        debug.smartStepTargets?.let { targets ->
                                            if (targets.isEmpty()) Text("No calls reported for this frame.")
                                            targets.forEach { target ->
                                                TextButton(enabled = debug.canSmartStep, onClick = { debug.chooseSmartStep(target) }) {
                                                    Text(target.label)
                                                }
                                            }
                                        }
                                    }
                                    if (debug.capabilities.optBoolean("force_step_over")) {
                                        TextButton(enabled = debug.framesCurrent && !debug.threadBusy,
                                            onClick = { debug.step("force_over") }) { Text("Force step over") }
                                    }
                                    if (debug.capabilities.optBoolean("restart_frame")) {
                                        TextButton(enabled = debug.canRestartFrame, onClick = { debug.step("drop_frame") }) {
                                            Text("Restart frame")
                                        }
                                        Text("Re-enter the selected function. Prior side effects remain.", fontSize = 12.sp)
                                    }
                                    if (debug.capabilities.optBoolean("step_back")) TextButton(onClick = { debug.step("back") }) { Text("↶ Step back") }
                                    if (debug.capabilities.optBoolean("run_to")) {
                                        WithDisabledReason(debug.movementSourceBlock(buffer)) { available ->
                                            TextButton(enabled = available, onClick = { debug.runToCursor(buffer) }) { Text("Run to cursor") }
                                            if (debug.capabilities.optBoolean("force_run_to")) {
                                                TextButton(enabled = available, onClick = { debug.runToCursor(buffer, force = true) }) { Text("Force run to cursor") }
                                            }
                                        }
                                    }
                                    if(debug.capabilities.optBoolean("run_to")||debug.capabilities.optBoolean("goto_targets")){
                                        var destinationLine by remember(buffer.debugIdentity,line){mutableStateOf((line+1).toString())}
                                        OutlinedTextField(destinationLine,{destinationLine=it},label={Text("Saved source line (1-based)")},singleLine=true)
                                        val destination=destinationLine.toIntOrNull()?.takeIf{it>0}?.minus(1)
                                        if(debug.capabilities.optBoolean("run_to"))WithDisabledReason(debug.movementSourceBlock(buffer) ?: if (destination == null) "Enter a positive source line number." else null) { available -> TextButton(enabled = available,onClick={destination?.let{debug.moveTo(buffer,it)}}){Text("Run to source line")} }
                                        if(debug.capabilities.optBoolean("goto_targets"))WithDisabledReason(debug.movementSourceBlock(buffer, jump = true) ?: if (destination == null) "Enter a positive source line number." else null) { available -> TextButton(enabled = available,onClick={destination?.let{debug.moveTo(buffer,it,true)}}){Text("Move instruction pointer to source line")} }
                                    }
                                }
                                if (debug.status == "running" && debug.supportsPause) {
                                    TextButton(enabled = debug.canPause, onClick = { debug.pause() }) { Text(if (debug.pausePending) "Pausing" else "Pause") }
                                }
                                if (debug.supportsBreakpointMute && (debug.status == "running" || debug.status == "paused")) {
                                    TextButton(enabled = debug.canMuteBreakpoints, onClick = { debug.toggleBreakpointMute() }) {
                                        Text(if (debug.breakpointsMuted) "Unmute breakpoints" else "Mute breakpoints")
                                    }
                                }
                                if (debug.supportsFunctionBreakpoints) {
                                    val name = functionName.trim()
                                    val supportsCondition = debug.capabilities.optBoolean("conditional_breakpoints")
                                    val supportsHit = debug.capabilities.optBoolean("hit_conditional_breakpoints")
                                    val condition = functionCondition.trim().takeIf { supportsCondition && it.isNotEmpty() }
                                    val hit = functionHit.trim().takeIf { supportsHit && it.isNotEmpty() }
                                    val entries = debug.functionBreakpoints
                                    val updating = entries.any { it.name == name }
                                    OutlinedTextField(functionName, { functionName = it.take(512) },
                                        label = { Text("Function name") }, singleLine = true)
                                    if (supportsCondition) OutlinedTextField(functionCondition, { functionCondition = it.take(4096) },
                                        label = { Text("Condition") }, singleLine = true)
                                    if (supportsHit) OutlinedTextField(functionHit, { functionHit = it.take(4096) },
                                        label = { Text("Hit condition") }, singleLine = true)
                                    TextButton(enabled = !debug.functionBreakpointsPending && name.isNotEmpty() &&
                                        (updating || entries.size < 128), onClick = {
                                            val entry = NativeFunctionBreakpoint(name, condition, hit)
                                            debug.replaceFunctionBreakpoints(if (updating) entries.map { if (it.name == name) entry else it }
                                                else entries + entry)
                                            functionName = ""; functionCondition = ""; functionHit = ""
                                        }) { Text(if (updating) "Update function breakpoint" else "Add function breakpoint") }
                                    entries.forEach { held ->
                                        Column {
                                            Text(buildString {
                                                append(held.name)
                                                held.condition?.let { append(" if $it") }
                                                held.hitCondition?.let { append(" hit $it") }
                                            })
                                            TextButton(enabled = !debug.functionBreakpointsPending, onClick = {
                                                functionName = held.name
                                                functionCondition = held.condition.orEmpty()
                                                functionHit = held.hitCondition.orEmpty()
                                            }) { Text("Edit function breakpoint ${held.name}") }
                                            TextButton(enabled = !debug.functionBreakpointsPending,
                                                onClick = { debug.replaceFunctionBreakpoints(entries - held) }) {
                                                Text("Remove function breakpoint ${held.name}")
                                            }
                                        }
                                    }
                                }
                                if (debug.canRestart) TextButton(onClick = { debug.restart() }) { Text("Restart") }
                                if (debug.active) TextButton(onClick = { debug.stop() }) { Text(if (debug.attachReading == null) "■ Stop" else "Detach") }
                            }
                            if (debug.owner == buffer.file.path) debug.targets.forEach { target -> TextButton(onClick = { scope.launch { debug.prepare(buffer, program = target.path) } }) { Text("Debug file ${target.path}") } }
                            if (debug.profiles.size > 1 || runChoices.size > 1) LaunchProfileSearch(launchFilter) { launchFilter = it }
                            val filteredDebug = debug.profiles.filter { launchProfileMatches(it, launchFilter) }
                            if ((debug.profiles.isNotEmpty() || runChoices.isNotEmpty()) && filteredDebug.isEmpty() && filteredRuns.isEmpty()) {
                                Text("No matching profiles.", fontSize = 12.sp)
                            }
                            filteredDebug.forEach { profile -> TextButton(onClick = { scope.launch{debug.launch(profile); opened = null} }) { Text(nativeDebugProfileLabel(profile)) } }
                            if (showRunTerminal != null) NativeRunProfiles(buffer, debug, filteredRuns, showRunTerminal)
                            if (debug.offer != null) TextButton(onClick = { scope.launch { debug.install() } }) { Text("⇩ Install debugger") }
                            if (debug.message.isNotBlank()) Text(debug.message, fontSize = 12.sp)
                            debug.catalogNotices.forEach{Text(it,fontSize=12.sp)}
                            debug.attachReading?.let{Text(it,fontSize=12.sp)}
                            if(debug.status!="paused"&&!debug.framesCurrent&&debug.frames.isNotEmpty()){
                                Text("Previous stack · no current pause confirmed",fontSize=12.sp)
                                var historyPage by remember(debug.frames){mutableStateOf(0)}
                                if(debug.frames.size>64)Row{WithDisabledReason(if (historyPage <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={historyPage--}){Text("Previous historical frames")} };WithDisabledReason(if ((historyPage+1)*64 >= debug.frames.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={historyPage++}){Text("Next historical frames")} }}
                                debug.frames.drop(historyPage*64).take(64).forEach{Text(it.optString("name","Frame"),fontSize=12.sp)}
                            }
                            if (recorded == null || codeHere) {
                                debug.breakpointRows(buffer).firstOrNull { it.optInt("line", -1) == line }?.let { mark ->
                                    val enabled = mark.opt("enabled") != false
                                    TextButton(onClick = { debug.toggle(buffer, line, enabled = !enabled) }) {
                                        Text(if (enabled) "Disable breakpoint" else "Enable breakpoint")
                                    }
                                }
                            }
                            if (debug.capabilities.optBoolean("conditional_breakpoints") && (recorded == null || codeHere)) {
                                OutlinedTextField(value = condition, onValueChange = { condition = it }, label = { Text("Breakpoint condition") })
                                TextButton(onClick = { debug.toggle(buffer, line, condition) }) { Text("✓ Apply condition") }
                            }
                            if ((recorded == null || codeHere) &&
                                (debug.capabilities.optBoolean("hit_conditional_breakpoints") || debug.capabilities.optBoolean("log_points"))) {
                                val mark = debug.breakpointRows(buffer).firstOrNull { it.optInt("line", -1) == line }
                                if (debug.capabilities.optBoolean("hit_conditional_breakpoints")) {
                                    val active = mark?.opt("hit_condition") as? String
                                    var hit by remember(buffer.debugIdentity, line, active) { mutableStateOf(active.orEmpty()) }
                                    OutlinedTextField(hit, { hit = it }, label = { Text("Breakpoint hit condition") }, singleLine = true)
                                    TextButton(enabled = hit.isNotBlank() || active != null,
                                        onClick = { debug.toggle(buffer, line, hitCondition = hit) }) { Text("Apply hit condition") }
                                }
                                if (debug.capabilities.optBoolean("log_points")) {
                                    val active = mark?.opt("log_message") as? String
                                    var log by remember(buffer.debugIdentity, line, active) { mutableStateOf(active.orEmpty()) }
                                    OutlinedTextField(log, { log = it }, label = { Text("Breakpoint log message") }, singleLine = true)
                                    TextButton(enabled = log.isNotBlank() || active != null,
                                        onClick = { debug.toggle(buffer, line, logMessage = log) }) { Text("Apply log message") }
                                }
                            }
                            NativeAdapterSourceView(debug,adapterInspection)
                            if (debug.status == "paused") {
                                Text("Source positions use captured launch/mapping text when bound. Matching text does not establish execution coverage.",fontSize=12.sp)
                                WithDisabledReason(if (debug.threadBusy) "Wait for the debugger thread request to finish." else null) { available -> TextButton(enabled = available,onClick={debug.readThreads()}){Text("Read threads")} }
                                if(debug.threadNotice.isNotEmpty())Text(debug.threadNotice,fontSize=12.sp)
                                debug.threadReading?.let{reading->
                                    var threadPage by remember(reading){mutableStateOf(0)}
                                    Text("${reading.threads.size} reported threads · pause ${reading.stop}",fontSize=12.sp)
                                    Row{WithDisabledReason(if (threadPage <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={threadPage--}){Text("Previous threads")} };Text("${threadPage+1} / ${(reading.threads.size+63)/64}",fontSize=12.sp);WithDisabledReason(if ((threadPage+1)*64 >= reading.threads.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={threadPage++}){Text("Next threads")} }}
                                    reading.threads.drop(threadPage*64).take(64).forEach{thread->WithDisabledReason(if (debug.threadBusy) "Wait for the debugger thread request to finish." else if (thread.id == reading.selected) "This thread is already selected." else null) { available -> TextButton(enabled = available,modifier=Modifier.semantics{selected=thread.id==reading.selected},onClick={debug.selectThread(reading,thread.id)}){Text((if(thread.id==reading.selected)"✓ " else "")+thread.name+" (#${thread.id})")} }}
                                }
                                OutlinedTextField(value = expressionDraft, onValueChange = {
                                    if (it.text != expressionDraft.text || it.selection != expressionDraft.selection) {
                                        debug.retireExpressionSuggestions()
                                    }
                                    expressionDraft = it
                                }, label = { Text("Expression") }, singleLine = true)
                                if (debug.canSuggestExpressions) {
                                    TextButton(enabled = !debug.expressionSuggestionsPending,
                                        onClick = { debug.suggestExpression(expression, expressionDraft.selection.end) }) {
                                        Text(if (debug.expressionSuggestionsPending) "Reading suggestions…" else "Suggest")
                                    }
                                    if (debug.expressionSuggestionsNotice.isNotEmpty()) {
                                        Text(debug.expressionSuggestionsNotice, fontSize = 12.sp)
                                    }
                                    debug.expressionSuggestions?.takeIf {
                                        debug.expressionSuggestionDraft == (expression to expressionDraft.selection.end)
                                    }?.let { rows ->
                                        if (rows.isEmpty()) Text("No expression suggestions.", fontSize = 12.sp)
                                        rows.forEach { option ->
                                            TextButton(onClick = {
                                                val end = option.start + option.length
                                                if (end <= expression.length) {
                                                    val text = expression.replaceRange(option.start, end, option.text)
                                                    val start = option.start + option.selectionStart
                                                    expressionDraft = TextFieldValue(text, TextRange(start, start + option.selectionLength))
                                                }
                                                debug.retireExpressionSuggestions()
                                            }) { Text(option.label) }
                                        }
                                    }
                                }
                                Row { TextButton(onClick = { debug.evaluate(expression) }) { Text("= Evaluate") }; TextButton(onClick = { debug.evaluate(expression, true) }) { Text("◉ Watch") } }
                                if (debug.canSetExpression) {
                                    val value = expressionAssignment
                                    if (value == null) {
                                        TextButton(enabled = expression.isNotBlank() && !debug.variableEditPending,
                                            onClick = { expressionAssignment = "" }) { Text("Set expression value…") }
                                    } else {
                                        OutlinedTextField(value, { expressionAssignment = it.take(16_384) },
                                            label = { Text("New value") })
                                        Row {
                                            TextButton(enabled = expression.isNotBlank() && !debug.variableEditPending,
                                                onClick = { debug.setExpression(expression, value) }) { Text("Set expression value") }
                                            TextButton(onClick = { expressionAssignment = null }) { Text("Cancel") }
                                        }
                                    }
                                }
                                if(debug.frameNotice.isNotEmpty())Text(debug.frameNotice,fontSize=12.sp)
                                if(debug.adapterSourceRequired)Text("This frame requires adapter-owned source. Workspace positions and breakpoint mutations are not inferred from its filename.",fontSize=12.sp)
                                WithDisabledReason(if (!(debug.framesCurrent)) "Pause again or refresh the current debugger stop." else null) { available -> TextButton(enabled = available,onClick={debug.readFrameVariables()}){Text("Read frame locals")} }
                                var framePage by remember(debug.frames){mutableStateOf(0)}
                                Text(if(debug.framesCurrent)"${debug.frames.size} reported frames" else "Previous stack · current stack unavailable",fontSize=12.sp)
                                if(debug.frames.size>64)Row{WithDisabledReason(if (framePage <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={framePage--}){Text("Previous frames")} };WithDisabledReason(if ((framePage+1)*64 >= debug.frames.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={framePage++}){Text("Next frames")} }}
                                debug.frames.drop(framePage*64).take(64).forEach { frame -> WithDisabledReason(if (!(debug.framesCurrent)) "Pause again or refresh the current debugger stop." else null) { available -> TextButton(enabled = available,onClick = { debug.select(frame) }) { Text(frame.optString("name", "Frame")) } } }
                                if(debug.variableTree.notice.isNotEmpty())Text(debug.variableTree.notice,fontSize=12.sp)
                                variableInspection?.let{inspection->debug.variableTree.groups.forEach{(group,nodes)->
                                    if(group=="locals")Text("Frame locals",fontSize=12.sp)
                                    NativeVariableRows(debug,nodes,inspection)
                                    if(group.startsWith("eval:")&&group.removePrefix("eval:") in debug.watches)TextButton(onClick={debug.removeWatch(group.removePrefix("eval:"))}){Text("Remove watch ${group.removePrefix("eval:")}")}
                                }}
                            }
                            }
                        }
                    }
                    if (line == paused && debug.variables.isNotEmpty()) {
                        Text(debug.variables.take(3).joinToString("  ") { "${it.optString("name")} = ${it.optString("value")}" },
                            fontSize = 11.sp, fontFamily = FontFamily.Monospace, maxLines = 1,
                            modifier = Modifier.offset(x = (-224).dp).width(220.dp).background(MaterialTheme.colorScheme.surfaceContainer).padding(3.dp).semantics { contentDescription = "Paused values" })
                    }
                }
            }
        }
    }
}

private fun launchProfileMatches(profile: JSONObject, search: String): Boolean {
    val name = profile.optString("name")
    return search.split(Regex("\\s+")).filter(String::isNotEmpty).all { name.contains(it, ignoreCase = true) }
}

@Composable
private fun LaunchProfileSearch(value: String, onChange: (String) -> Unit) {
    OutlinedTextField(value, onChange, label = { Text("Filter launch profiles") },
        singleLine = true, modifier = Modifier.fillMaxWidth())
}

@Composable
private fun NativeRunProfiles(buffer: DocumentBuffer, debug: NativeDebugger, profiles: List<JSONObject>, terminal: (String) -> Unit) {
    val scope = rememberCoroutineScope()
    if (debug.owner != buffer.file.path) return
    val disabled = when {
        debug.runningProfile -> "Wait for the current Run request."
        debug.active -> "Stop the current debugger session first."
        buffer.dirty -> "Save the current source before launching."
        buffer.saving -> "Wait for this source to finish saving."
        else -> null
    }
    profiles.forEach { profile ->
        WithDisabledReason(disabled) { available ->
            TextButton(enabled = available, onClick = { scope.launch { debug.runProfile(profile, buffer, terminal) } }) {
                Text("Run ${profile.optString("name")}")
            }
        }
    }
}

@Composable private fun NativeVariableRows(debug:NativeDebugger,nodes:List<NativeVariableNode>,inspection:String){
    var page by remember(nodes){mutableStateOf(0)}
    if(nodes.size>64)Row{WithDisabledReason(if (page <= 0) "You’re on the first page." else null) { available -> TextButton(enabled = available,onClick={page--}){Text("Previous values")} };WithDisabledReason(if ((page+1)*64 >= nodes.size) "You’re on the last page." else null) { available -> TextButton(enabled = available,onClick={page++}){Text("Next values")} }}
    nodes.drop(page*64).take(64).forEach{node->key(node.id){
        val expanded=debug.variableTree.expansions[node.id]
        Column(Modifier.padding(start=if(node.depth==0)0.dp else 8.dp)){
            if(node.reference==null)Text("${node.name} = ${node.value}",fontSize=12.sp)
            else WithDisabledReason(if (expanded?.pending != null) "A read of this value is already in progress." else null) { available -> TextButton(enabled = available,onClick={if(expanded!=null)debug.variableTree.collapse(node,inspection) else debug.expandVariable(node,inspection)},modifier=Modifier.semantics{contentDescription=if(expanded!=null)"Collapse ${node.name}" else "Expand ${node.name}"}){Text("${if(expanded!=null)"▾" else "▸"} ${node.name} = ${node.value}")} }
            if (node.writableContainer != null && debug.capabilities.optBoolean("set_variable")) {
                var draft by remember(node.id) { mutableStateOf<String?>(null) }
                val value = draft
                if (value == null) {
                    TextButton(enabled = !debug.variableEditPending, onClick = { draft = node.value }) {
                        Text("Edit ${node.name}")
                    }
                } else {
                    OutlinedTextField(value, { draft = it.take(16_384) }, label = { Text("New value for ${node.name}") })
                    Row {
                        TextButton(enabled = !debug.variableEditPending,
                            onClick = { debug.editVariable(node, inspection, value) }) { Text("Set value") }
                        TextButton(onClick = { draft = null }) { Text("Cancel") }
                    }
                }
            }
            expanded?.let{reading->
                if(reading.message.isNotEmpty())Text(reading.message,fontSize=12.sp)
                NativeVariableRows(debug,reading.children,inspection)
                if(reading.pending==null&&reading.children.isEmpty()&&reading.message!="No reported children.")TextButton(onClick={debug.expandVariable(node,inspection)}){Text("Retry children for ${node.name}")}
            }
        }
    }}
}
</ui:copy>

## Fade chrome while keeping layout synchronous

Match the browser and Apple curve with 80 ms preview feedback, 100 ms tab
emphasis and 120 ms search reveals. Material controls retain their native press
feedback and menu presentation. Key tab animation state by tab identity so reordering cannot inherit another
tab's emphasis. Animate the tab's color and the overlay's layer
alpha, never pane dimensions, editor content or drag destination bounds. The
preview changes shape immediately when the target changes. A composition-owned
animation is canceled when its panel disappears; there is no delayed dismissal
or callback that can act on obsolete source. Compose's system duration scale
also disables these animations when the user removes animations.

<ui:copy id="simple-android-motion">

// Compose's animation clock honors the system animator duration scale.
private val SimpleMotionEasing = androidx.compose.animation.core.CubicBezierEasing(0f, 0f, .2f, 1f)
private const val SIMPLE_FEEDBACK_MS = 80
private const val SIMPLE_EMPHASIS_MS = 100
private const val SIMPLE_REVEAL_MS = 120
@Composable private fun Modifier.simpleReveal(milliseconds: Int = SIMPLE_REVEAL_MS): Modifier {
    val opacity = remember { androidx.compose.animation.core.Animatable(0f) }
    LaunchedEffect(Unit) {
        opacity.animateTo(1f, androidx.compose.animation.core.tween(milliseconds, easing = SimpleMotionEasing))
    }
    return this.graphicsLayer { alpha = opacity.value }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/Pane.kt"><ui:paste select="#simple-0d1e071614-0"/><ui:paste select="#simple-android-pane-edges"/><ui:paste select="#simple-android-search-model"/><ui:paste select="#simple-android-language-preview"/><ui:paste select="#simple-android-table-grid"/><ui:paste select="#simple-android-table-editor"/><ui:paste select="#simple-0d1e071614-1"/><ui:paste select="#simple-android-package-reading"/><ui:paste select="#simple-android-debug-rail"/><ui:paste select="#simple-android-motion"/></ui:file>

</ui:doc>
