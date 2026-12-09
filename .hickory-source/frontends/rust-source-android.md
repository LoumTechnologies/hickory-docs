<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Mount the Rust source editor in Android Simple

The workspace keeps the draft, loaded save guard and file identity. An
opt-in build takes the source view from the Rust editor library. The same File
menu still saves through the workspace. The ordinary build keeps the complete
Compose presentation, including its existing inline widgets.

<ui:copy id="android-standard-source-mount">
package com.hickorydocs.simple

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier

@Composable
internal fun WorkspaceFileEditor(
    buffer: DocumentBuffer,
    modifier: Modifier,
    engine: Engine?,
    current: () -> Boolean,
    focus: () -> Unit,
    save: () -> Unit,
    standard: @Composable () -> Unit,
) = standard()
</ui:copy>

In the opt-in Android build, sources above 8,388,608 UTF-16 units keep
the Rust buffer in the workspace after the first edit. Typing publishes only
selection and revision state. Reopening the pane reuses the draft and its
undo history. The
standard Compose path and smaller source files still use their existing
draft storage. Language synchronization for the retained draft needs a
range-based provider path. Guarded publication reads an immutable Rust revision on a worker and uses the
same captured physical guard and saved baseline as the Compose editor.

Read a bounded prefix while the worker opens Rust source. Open UTF-8 on the
worker and hand ownership to the mounted pane on the main thread. If the pane
closes first, dispose the prepared buffer without mounting it.

Scan Markdown using a separate retained Rust snapshot after the view mounts.
Only use the scan if the workspace revision and the mounted source still
match. Anchor a gutter action to the visible opening row. A floating preview
can typeset an equation or show an editable table while the underlying source
and native selection stay mounted. Grid commits use the same snapshot and undo
history as direct source edits.

The opening rows can supply read-only previews while the exact scan is
pending. Run the two scans independently so an older full parse does not
delay a newer opening preview. Both scans carry their mounted snapshot.
Only the exact scan enables table writes.
Start scans from the mounted text changes that also invalidate Find. A caret
move advances the workspace intent for reviewed commands, but keeps its
existing preview snapshot and leaves the scan worker alone.

Selection commands offer the new primary range to the mounted control
before changing the workspace mirror. A composing or retired view can
refuse it without falling back to a different editor. Once the workspace
and native primary agree, present the remaining authored ranges against
that same snapshot. A direct caret move retires the secondary ranges.

Send ordinary hardware keys and committed input to the mounted view as a
single replacement batch for the exact selection set. The view admits each
change and records one native history entry. Its callback mirrors the result
and the workspace projects the new carets. Edit Undo and Redo read that same
native history. A local grouped history entry retains the directed primary
and every secondary range on both sides of the edit. Restore the workspace
roster after the native source notification advances the mirror and only
while the primary still agrees. Backspace and Forward Delete use the same
revision guard and can merge caret deletions into one native undo entry.
Opening an IME composition retires the secondary selections
while Android continues to own the marked text at the primary caret.

Build JNI with HICKORY_EDITOR_COLLABORATION=1 and pass
-PeditorLiveRooms=true with editorJniDir to opt into workspace rooms.
The room build opens a saved preview for an eligible source tab.
Check the physical guard and exact saved source before attaching a socket.
For a launch observation, let the already mounted editor track the confirmed
source first. Then stage that revision on the same buffer and view. Until
this decision, the observed source can be read and selected.
Keep the replica with the workspace buffer while switching tabs. The room
owns publication, so Save confirms the engine's bytes and adopts its new
guard without sending a standalone file write.

Inline equations use the same captured snapshot as the gutter. The native
editor measures their source ranges and keeps ownership of selection and
input. A typeset preview covers only that rectangle, so the surrounding text
stays in place. The source is visible during editing, before rendering
finishes, or when the formula does not fit legibly in the measured space.
Prepare the gutter and equation indexes on the scan worker. Look up gutter
anchors by authored row and inline equations by UTF-16 source offset. When one
authored line wraps across the viewport, the native layout narrows the lookup
to the visible continuation before measuring individual equations.

Pass `-PeditorSoftWrap=prose` or `-PeditorSoftWrap=code` in the opt-in Rust
build to use shared balanced wrapping. The native source window still owns
touch, selection and input method events. Gutter previews resolve their
authored source positions after the visual rows are laid out. Committed local
changes carry untouched preview rows to the new source revision while the
scan is pending. Keep those carried previews read-only until the scan returns
an index for that revision.

The mounted EditText reports a short insertion after it reaches the workspace
draft. Capture that revision and caret before asking the existing language
service for offers. The Edit command and Ctrl+Space use the same request
location. A native key or a tap can accept a current offer through the normal
guarded edit and history path, with Tab selecting the replace range and Return
the insert range. Let the popup handle its arrow keys before the native editor
moves the source caret. Keeping the offer rows in a floating popup leaves the
editor's viewport and input connection in place.

<ui:copy id="android-rust-source-mount">
package com.hickorydocs.simple

import android.graphics.Rect
import android.view.KeyEvent
import android.view.View
import android.view.ViewTreeObserver
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.absoluteOffset
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.ui.Modifier
import androidx.compose.ui.AbsoluteAlignment
import androidx.compose.ui.Alignment
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.TextRange
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Popup
import androidx.compose.ui.window.PopupProperties
import androidx.core.view.ViewCompat
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.hickorydocs.editor.EditorBuffer
import org.hickorydocs.editor.EditorMarkdownBlock
import org.hickorydocs.editor.EditorMarkdownCell
import org.hickorydocs.editor.EditorSnapshot
import org.hickorydocs.editor.EditorRoom
import org.hickorydocs.editor.RustEditor
import org.hickorydocs.editor.RustEditorView
import org.hickorydocs.editor.SoftWrap
import org.hickorydocs.editor.SourceChange
import org.hickorydocs.editor.SourceOccurrenceHighlight
import org.hickorydocs.editor.SourceReplacement
import org.hickorydocs.editor.SourceSelection

@Composable
internal fun WorkspaceFileEditor(
    buffer: DocumentBuffer,
    modifier: Modifier,
    engine: Engine?,
    current: () -> Boolean,
    focus: () -> Unit,
    save: () -> Unit,
    standard: @Composable () -> Unit,
) {
    val currentFocus by rememberUpdatedState(focus)
    val currentSave by rememberUpdatedState(save)
    val binding = remember(buffer) {
        RustFileBinding(buffer, BuildConfig.EDITOR_LIVE_ROOMS && buffer.startupObservation)
    }
    val captureFind = remember(binding) { binding::captureFind }
    var failed by remember(buffer) { mutableStateOf(false) }
    var document by remember(buffer) { mutableStateOf<EditorBuffer?>(null) }
    var view by remember(buffer) { mutableStateOf<RustEditorView?>(null) }
    val palette = LocalIDEEditorPalette.current
    val markdown = isMarkdownSource(buffer.file.path)
    val sansProse = LocalSansMarkdownProse.current
    val proseTypeface = when {
        !markdown -> android.graphics.Typeface.MONOSPACE
        sansProse -> android.graphics.Typeface.SANS_SERIF
        else -> android.graphics.Typeface.SERIF
    }
    val scope = rememberCoroutineScope()
    val caretLanguage = remember(buffer, binding, scope) { RustCaretLanguage(buffer, binding, scope) }
    val assets = LocalContext.current.assets
    val pairRules = remember(assets) { SimpleEnterRules.load(assets) }

    LaunchedEffect(binding) {
        val existing = buffer.liveSource as? RustWorkspaceRoom
        if (existing != null) {
            val initial = buffer.state.text
            binding.open(initial, initial.toString(), existing.room.buffer, existing)
            document = existing.room.buffer
            return@LaunchedEffect
        }
        val retained = buffer.retainedDraft as? RustWorkspaceDraft
        if (retained != null) {
            binding.resume(retained)
            document = retained.document
            return@LaunchedEffect
        }
        val initial = buffer.state.text
        val address = if (BuildConfig.EDITOR_LIVE_ROOMS) WorkspaceRoomAddress.capture(buffer, engine, current) else null
        val owner = coroutineContext[Job]!!
        withContext(Dispatchers.Default) {
            val source = initial.toString()
            var live: RustWorkspaceRoom? = null
            val opened = if (source.isWellFormedUtf16()) {
                try {
                    val utf8 = source.toByteArray(Charsets.UTF_8)
                    if (address != null && utf8.size <= 4 * 1024 * 1024) {
                        live = runCatching { RustWorkspaceRoom(buffer, address, utf8) }.getOrNull()
                    }
                    live?.room?.buffer ?: EditorBuffer(utf8)
                }
                catch (_: LinkageError) { null }
            } else null
            withContext(NonCancellable + Dispatchers.Main.immediate) {
                if (!owner.isActive) {
                    if (live != null) live?.close() else opened?.close()
                }
                else if (opened == null) failed = true
                else {
                    live?.let { buffer.liveSource = it; buffer.liveSourceStatus = "Live room · checking saved source" }
                    binding.open(initial, source, opened, live)
                    document = opened
                }
            }
        }
    }
    DisposableEffect(binding) {
        onDispose { binding.close() }
    }
    LaunchedEffect(view, failed, engine) {
        val mounted = view ?: return@LaunchedEffect
        if (failed) return@LaunchedEffect
        snapshotFlow {
            RustWorkspaceProjection(buffer.state.text, buffer.state.selection, buffer.startupObservation,
                buffer.sourceSelection, buffer.multiRanges)
        }.collect { projection ->
            if (!binding.synchronize(mounted, projection.source, projection.mirrorSelection)) failed = true
            else {
                binding.presentSecondarySelections(mounted, projection.selection, projection.ranges)
                if (!projection.observed) binding.joinAfterStartup(mounted, engine, current)
        }
        }
    }
    val mounted = view
    val cursorVisible = !buffer.readOnly && !buffer.saving
    if (mounted != null && !failed) {
        androidx.compose.runtime.SideEffect {
            if (mounted.typeface != proseTypeface && !mounted.hasSourceComposition) mounted.typeface = proseTypeface
            mounted.setTextColor(palette.foreground.toArgb())
            mounted.setHighlightColor(palette.selection.toArgb())
            mounted.isCursorVisible = cursorVisible
            mounted.showSoftInputOnFocus = cursorVisible
        }
    }
    val authorship = buffer.currentAuthorship
    LaunchedEffect(mounted, failed, authorship, binding.contentRevision, palette) {
        if (mounted == null || failed) return@LaunchedEffect
        val foreground = palette.foreground
        val background = palette.background
        val faded = androidx.compose.ui.graphics.lerp(background, foreground, recordedAgentOpacity).toArgb()
        binding.presentAuthorship(mounted, authorship, faded)
    }
    DisposableEffect(buffer, mounted, failed) {
        val requestFocus: () -> Unit = { mounted?.requestFocus(); Unit }
        val sourcePosition = binding::sourcePosition
        val sourceEdited = binding::workspaceEdited
        val selectMountedSource = binding::selectWorkspaceRange
        val replaceMountedSelections = binding::replaceSelections
        val completeAtCaret: () -> Unit = {
            if (mounted != null && mounted.requestFocus()) caretLanguage.request(mounted)
        }
        val showSignature: () -> Unit = {
            if (mounted != null && mounted.requestFocus()) caretLanguage.refreshSignature(mounted)
        }
        if (mounted != null && !failed) {
            buffer.focusSource = requestFocus
            buffer.sourcePosition = sourcePosition
            buffer.sourceEdited = sourceEdited
            buffer.selectMountedSource = selectMountedSource
            buffer.replaceMountedSelections = replaceMountedSelections
            buffer.mountedSourceHistory = binding
            buffer.showCaretCompletions = completeAtCaret
            buffer.showCaretSignature = showSignature
        }
        onDispose {
            if (buffer.focusSource === requestFocus) buffer.focusSource = null
            if (buffer.sourcePosition === sourcePosition) buffer.sourcePosition = null
            if (buffer.sourceEdited === sourceEdited) buffer.sourceEdited = null
            if (buffer.selectMountedSource === selectMountedSource) buffer.selectMountedSource = null
            if (buffer.replaceMountedSelections === replaceMountedSelections) buffer.replaceMountedSelections = null
            if (buffer.mountedSourceHistory === binding) buffer.mountedSourceHistory = null
            if (buffer.showCaretCompletions === completeAtCaret) buffer.showCaretCompletions = null
            if (buffer.showCaretSignature === showSignature) buffer.showCaretSignature = null
            if (mounted != null) caretLanguage.dismiss()
        }
    }

    val opened = document
    when {
        failed -> standard()
        opened == null -> Text(
            buffer.state.text.take(2048).toString().trimEnd { it.isHighSurrogate() },
            modifier = modifier.fillMaxSize().background(palette.background).padding(8.dp),
            fontFamily = if (markdown) markdownProseFamily(sansProse) else FontFamily.Monospace, color = palette.foreground, fontSize = 13.sp, lineHeight = 18.sp,
        )
        else -> Box(modifier.fillMaxSize().background(palette.background)) {
            val wrap = when (BuildConfig.EDITOR_SOFT_WRAP) {
                "prose" -> SoftWrap.PROSE
                "code" -> SoftWrap.CODE
                else -> SoftWrap.OFF
            }
            RustEditor(opened, Modifier.fillMaxSize(), binding::admit, binding::changed, softWrap = wrap) { editor ->
                editor.typeface = proseTypeface
                editor.textSize = 13f
                editor.setLineSpacing(2f * editor.resources.displayMetrics.density, 1f)
                view = editor
                binding.mount(editor)
                editor.onSourceSelectionChange = binding::selectionChanged
                editor.onSourceTransaction = binding::changedMany
                editor.onTypedSourceInsertion = { typed -> caretLanguage.typed(editor, typed) }
                editor.handleSourceKeyDown = { event ->
                    followRustCaretLink(buffer, editor, event) || caretLanguage.key(editor, event)
                }
                caretLanguage.focused = editor.hasFocus()
                editor.commitSelectionInput = { entered ->
                    if (buffer.multiRanges.size > 1) binding.replaceSelections(entered)
                    else binding.pairInput(entered, pairRules) { caretLanguage.typed(editor, entered) }
                }
                editor.onNativeCompositionStart = {
                    buffer.clearMulti()
                    caretLanguage.dismiss()
                    caretLanguage.retireOccurrences()
                }
                editor.deleteSelectionInput = { backward ->
                    if (buffer.multiRanges.size > 1) binding.deleteSelections(backward)
                    else if (backward) binding.pairInput(null, pairRules) {}
                    else null
                }
                editor.onSourceSelectionGroupChange = binding::restoreSelectionGroup
                editor.setBackgroundColor(android.graphics.Color.TRANSPARENT)
                editor.onFocusChangeListener = android.view.View.OnFocusChangeListener { _, focused ->
                    caretLanguage.focused = focused
                    if (focused) currentFocus()
                    else {
                        caretLanguage.dismiss()
                        caretLanguage.retireOccurrences()
                    }
                }
                editor.setOnKeyListener { _, key, event ->
                    if (key == KeyEvent.KEYCODE_S && event.action == KeyEvent.ACTION_DOWN &&
                        (event.isCtrlPressed || event.isMetaPressed)
                    ) {
                        currentFocus()
                        currentSave()
                        true
                    } else false
                }
            }
            if (mounted != null) {
                RustFileLinks(buffer, mounted, binding)
                RustMarkdownRail(buffer, mounted, binding)
                caretLanguage.PopupAtCaret(mounted)
                if (buffer.showFind) NativeFindPanel(
                    buffer, Modifier.align(Alignment.TopEnd).padding(4.dp).widthIn(max = 360.dp).fillMaxWidth(),
                    binding.contentRevision, captureFind,
                )
            }
        }
    }
}

// Keep link geometry on the native viewport while leaving authored text
// available to the input control. Only a current snapshot can follow a link.
private fun followRustCaretLink(buffer: DocumentBuffer, view: RustEditorView, event: KeyEvent): Boolean {
    if (event.action != KeyEvent.ACTION_DOWN || event.keyCode != KeyEvent.KEYCODE_ENTER ||
        !event.hasModifiers(KeyEvent.META_CTRL_ON or KeyEvent.META_SHIFT_ON) || view.hasSourceComposition) return false
    val open = buffer.followWorkspaceLink ?: return false
    val selection = view.sourceSelection().asTextRange()
    val link = buffer.inlineMarkup.linkAtCaret(buffer.text, selection.min, selection.max) ?: return false
    open(link.href)
    return true
}

@Composable
private fun RustFileLinks(buffer: DocumentBuffer, view: RustEditorView, binding: RustFileBinding) {
    val path = buffer.file.path
    val revision = binding.contentRevision
    val source = buffer.text
    LaunchedEffect(buffer, path, revision, source) {
        if (!isMarkdownSource(path) || source.length > 200_000) return@LaunchedEffect
        val reading = withContext(Dispatchers.Default) { computeInlineMarkup(source, path) }
        if (buffer.file.path == path && binding.contentRevision == revision && buffer.matchesSource(source)) {
            buffer.inlineMarkup = reading
        }
    }
    val reading = buffer.inlineMarkup
    LaunchedEffect(view, reading, revision, path) {
        if (!isMarkdownSource(path) || reading.source != source) return@LaunchedEffect
        view.sourceSnapshot().use { base ->
            if (base.read(0, base.length) != source) return@use
            val literals = reading.marks.filter { it.kind == "literal-font" || it.kind == "code" }
                .sortedBy { it.from }.map { it.from.toLong() until it.to.toLong() }
            view.presentLiteralFont(base, literals)
        }
    }
    if (reading.source != source || reading.links.isEmpty()) return
    var visible by remember(view, reading, revision, path) { mutableStateOf<List<Pair<InlineLink, Rect>>>(emptyList()) }
    DisposableEffect(view, reading, revision, path) {
        val base = view.sourceSnapshot()
        fun measure() {
            val viewport = view.visibleSourceViewport(base)
            visible = if (viewport == null) emptyList() else reading.links.asSequence()
                .filter { it.from.toLong() in viewport.offsets }
                .mapNotNull { link ->
                    view.visibleInlineSourceRect(base, link.from.toLong() until link.to.toLong())?.let { link to it }
                }.toList()
        }
        val observer = view.viewTreeObserver
        val scroll = ViewTreeObserver.OnScrollChangedListener { measure() }
        val layout = View.OnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> measure() }
        if (base.read(0, base.length) == reading.source) {
            observer.addOnScrollChangedListener(scroll)
            view.addOnLayoutChangeListener(layout)
            measure()
        }
        onDispose {
            if (observer.isAlive) observer.removeOnScrollChangedListener(scroll)
            view.removeOnLayoutChangeListener(layout)
            base.close()
        }
    }
    val density = LocalDensity.current
    for ((link, bounds) in visible) {
        val width = with(density) { bounds.width().toDp() }
        Box(Modifier.absoluteOffset { IntOffset(bounds.left, bounds.top) }
            .width(width).height(with(density) { bounds.height().toDp() })
            .semantics { contentDescription = source.substring(link.from, link.to) }
            .then(if (buffer.readOnly) Modifier.clickable {
                if (!view.hasSourceComposition && binding.contentRevision == revision &&
                    buffer.file.path == path && buffer.matchesSource(reading.source)) {
                    buffer.followWorkspaceLink?.invoke(link.href)
                }
            } else Modifier), contentAlignment = Alignment.BottomStart) {
            Box(Modifier.width(width).height(1.dp).background(MaterialTheme.colorScheme.primary))
        }
    }
}

// The mounted edit and provider share authored UTF-16 coordinates. Keep
// occurrence replies independent of the completion and signature popups.
// Accessibility actions use the same guarded navigation as hardware keys.
private class RustCaretLanguage(
    private val buffer: DocumentBuffer,
    private val binding: RustFileBinding,
    private val scope: CoroutineScope,
) {
    private class Request(val service: NativeLanguage, val revision: Long, val caret: TextRange, val trigger: String?)
    private data class OccurrenceReading(
        val service: NativeLanguage,
        val provider: Int?,
        val revision: Long,
        val caret: TextRange,
        val marks: List<NativeOccurrence>,
    )
    private var occurrences by mutableStateOf<OccurrenceReading?>(null)
    private var occurrenceEpoch = 0
    private var request by mutableStateOf<Request?>(null)
    private var selected by mutableStateOf(0)
    private var signatureRequest by mutableIntStateOf(0)
    private var applying: Job? = null
    var focused by mutableStateOf(false)

    private fun readable(view: RustEditorView): Boolean =
        view.isAttachedToWindow && view.hasFocus() && !view.hasSourceComposition &&
            buffer.retainedDraft == null && buffer.sourceSelection.collapsed && buffer.multiRanges.size < 2 &&
            view.sourceSelection().asTextRange() == buffer.sourceSelection

    private fun writable(view: RustEditorView): Boolean =
        readable(view) && !buffer.readOnly && !buffer.saving && !buffer.resourceDeleted

    private fun current(view: RustEditorView, query: Request): Boolean =
        writable(view) && buffer.language === query.service && buffer.sourceRevision == query.revision &&
            buffer.sourceSelection == query.caret

    fun request(view: RustEditorView, trigger: String? = null): Boolean {
        val service = buffer.language ?: return false
        if (!writable(view) || buffer.snippets.isActive) return false
        if (applying?.isActive == true) dismiss()
        selected = 0
        request = Request(service, buffer.sourceRevision, buffer.sourceSelection, trigger)
        return true
    }

    fun refreshSignature(view: RustEditorView) {
        if (buffer.language != null && readable(view)) signatureRequest++
    }

    fun typed(view: RustEditorView, text: String) {
        val trigger = nativeCaretTrigger(text, buffer.language?.completionTriggers.orEmpty())
        if (trigger != null || isNativeCompletionPrefix(text)) request(view, trigger)
    }

    fun dismiss() {
        request = null
        applying?.cancel()
        applying = null
        buffer.language?.cancelCompletion()
    }

    fun retireOccurrences() {
        occurrenceEpoch++
        occurrences = null
    }

    private fun offers(view: RustEditorView): List<NativeLanguageCompletion> {
        val query = request ?: return emptyList()
        if (!current(view, query)) return emptyList()
        return query.service.suggestions.filter(query.service::canAcceptCompletion)
    }

    private fun choose(view: RustEditorView, item: NativeLanguageCompletion, insertAtCaret: Boolean = true) {
        val service = request?.service ?: return
        if (!writable(view) || !service.canAcceptCompletion(item)) return
        request = null
        applying = scope.launch { service.accept(item, insertAtCaret = insertAtCaret) }
    }

    fun key(view: RustEditorView, event: KeyEvent): Boolean {
        if (event.action != KeyEvent.ACTION_DOWN || view.hasSourceComposition) return false
        if (event.keyCode == KeyEvent.KEYCODE_SPACE && event.hasModifiers(KeyEvent.META_CTRL_ON)) return request(view)
        if (event.hasModifiers(KeyEvent.META_CTRL_ON or KeyEvent.META_ALT_ON) &&
            (event.keyCode == KeyEvent.KEYCODE_DPAD_UP || event.keyCode == KeyEvent.KEYCODE_DPAD_DOWN)) {
            return moveOccurrence(view, event.keyCode == KeyEvent.KEYCODE_DPAD_DOWN)
        }
        if (!event.hasNoModifiers()) return false
        if (event.keyCode == KeyEvent.KEYCODE_ESCAPE && (request != null || applying?.isActive == true)) {
            dismiss()
            return true
        }
        val items = offers(view)
        if (items.isEmpty() || view.visibleSourceCaretRect() == null) return false
        return when (event.keyCode) {
            KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN -> {
                val step = if (event.keyCode == KeyEvent.KEYCODE_DPAD_DOWN) 1 else items.lastIndex
                selected = (selected + step) % items.size
                true
            }
            KeyEvent.KEYCODE_TAB, KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER -> {
                choose(view, items[selected.coerceIn(items.indices)], event.keyCode != KeyEvent.KEYCODE_TAB)
                true
            }
            else -> false
        }
    }

    private fun moveOccurrence(view: RustEditorView, forward: Boolean): Boolean {
        val reading = occurrences ?: return false
        if (!readable(view) || buffer.language !== reading.service ||
            reading.service.caretProviderVersion != reading.provider || buffer.sourceRevision != reading.revision ||
            buffer.sourceSelection != reading.caret) return false
        val target = nativeOccurrenceTarget(reading.marks, reading.caret.start, forward) ?: return false
        val offset = target.from.toLong()
        return binding.confirmedSnapshot(view)?.use { view.selectSource(it, SourceSelection(offset, offset)) } ?: false
    }

    @Composable fun PopupAtCaret(view: RustEditorView) {
        val service = buffer.language
        val revision = buffer.sourceRevision
        val caret = buffer.sourceSelection
        val provider = service?.caretProviderVersion
        val query = request
        val observedSignatureRequest = signatureRequest
        val primary = MaterialTheme.colorScheme.primary
        val reading = occurrences
        val occurrenceActions = focused && reading != null && reading.marks.size > 1 &&
            reading.service === service && reading.provider == provider &&
            reading.revision == revision && reading.caret == caret
        DisposableEffect(view, occurrenceActions) {
            if (!occurrenceActions) return@DisposableEffect onDispose {}
            val next = ViewCompat.addAccessibilityAction(view, "Next occurrence") { _, _ -> moveOccurrence(view, true) }
            val previous = ViewCompat.addAccessibilityAction(view, "Previous occurrence") { _, _ -> moveOccurrence(view, false) }
            onDispose {
                ViewCompat.removeAccessibilityAction(view, next)
                ViewCompat.removeAccessibilityAction(view, previous)
            }
        }
        LaunchedEffect(view, service, provider, revision, caret, focused, primary) {
            occurrences = null
            if (service == null || !focused || !readable(view)) return@LaunchedEffect
            val epoch = occurrenceEpoch
            val source = buffer.text
            val snapshot = binding.confirmedSnapshot(view) ?: return@LaunchedEffect
            snapshot.use {
                delay(125)
                val marks = service.readOccurrences(source, caret.start).sortedBy { mark -> mark.from }
                currentCoroutineContext().ensureActive()
                if (occurrenceEpoch != epoch || buffer.language !== service || service.caretProviderVersion != provider ||
                    buffer.sourceRevision != revision || buffer.sourceSelection != caret || !readable(view)) return@use
                view.presentOccurrences(snapshot, caret.start.toLong(), marks.map { mark ->
                    SourceOccurrenceHighlight(mark.from.toLong(), mark.to.toLong(),
                        primary.copy(alpha = if (mark.write) .28f else .15f).toArgb())
                })
                occurrences = OccurrenceReading(service, provider, revision, caret, marks)
            }
        }
        LaunchedEffect(query, service, provider, revision, caret, focused) {
            if (query == null || !current(view, query)) return@LaunchedEffect
            delay(100)
            if (request === query && current(view, query)) service?.complete(query.trigger, atCaret = true)
        }
        var hint by remember(view, service, provider, revision, caret, focused) { mutableStateOf<NativeCallHint?>(null) }
        // A menu refresh keeps the completion selection and uses the same guarded popup as typing.
        LaunchedEffect(view, service, provider, revision, caret, focused, observedSignatureRequest) {
            if (service == null || !focused || !readable(view)) return@LaunchedEffect
            val source = buffer.text
            delay(125)
            val result = service.readCallHint(source, caret.start)
            if (signatureRequest == observedSignatureRequest && buffer.language === service &&
                service.caretProviderVersion == provider && buffer.sourceRevision == revision &&
                buffer.sourceSelection == caret && readable(view)) hint = result
        }
        val items = if (focused) offers(view) else emptyList()
        if (items.isEmpty() && hint == null) return
        var rect by remember(view, revision, caret) { mutableStateOf(view.visibleSourceCaretRect()) }
        DisposableEffect(view, revision, caret) {
            val observer = view.viewTreeObserver
            val measure = ViewTreeObserver.OnPreDrawListener {
                rect = view.visibleSourceCaretRect()
                true
            }
            observer.addOnPreDrawListener(measure)
            onDispose { if (observer.isAlive) observer.removeOnPreDrawListener(measure) }
        }
        val anchor = rect ?: return
        Popup(offset = IntOffset(anchor.left, anchor.bottom), onDismissRequest = ::dismiss,
            properties = PopupProperties(focusable = false)) {
            NativeCaretCompletionRows(items, selected, hint, service) { choose(view, it) }
        }
    }
}

private data class RustWorkspaceProjection(
    val source: CharSequence,
    val mirrorSelection: TextRange,
    val observed: Boolean,
    val selection: TextRange,
    val ranges: List<NativeSourceEdit>,
)

private data class RustMarkdownReading(
    val base: EditorSnapshot,
    val previews: MarkdownViewportIndex,
    val opening: Boolean,
    val revision: Long,
)

private class MarkdownViewportIndex(blocks: List<EditorMarkdownBlock>) {
    private val rail = blocks.filter { it.inline == null }.sortedBy { it.firstLine }
    private val inline = blocks.filter { it.inline != null }.sortedBy { it.inline!!.first }

    fun retaining(base: EditorSnapshot, changes: List<SourceChange>, current: RustEditorView): MarkdownViewportIndex {
        val ordered = changes.sortedBy { it.start }
        val retained = (rail + inline).mapNotNull { block ->
            val before = base.lineOffsets(block.firstLine) ?: return@mapNotNull null
            val last = base.lineOffsets(block.endLine - 1) ?: return@mapNotNull null
            val start = before.first
            val end = last.last + 1
            var shift = 0L
            for (change in ordered) {
                if (end <= change.start) break
                if (start < change.start + change.removed.length) return@mapNotNull null
                shift += change.inserted.length - change.removed.length
            }
            val (firstLine, firstColumn) = current.sourcePosition(start + shift) ?: return@mapNotNull null
            if (firstColumn != 0L) return@mapNotNull null
            val inline = block.inline?.let { (it.first + shift)..(it.last + shift) }
            val rows = block.rows.map { row -> row.map { cell ->
                cell.copy(start = cell.start?.plus(shift), end = cell.end?.plus(shift))
            } }
            block.copy(firstLine = firstLine, endLine = firstLine + block.endLine - block.firstLine, inline = inline, rows = rows)
        }
        return MarkdownViewportIndex(retained)
    }

    fun railIn(lines: LongRange) = rail.startingIn(lines) { it.firstLine }

    fun inlineIn(offsets: LongRange) = inline.startingIn(offsets) { it.inline!!.first }
        .filter { it.inline!!.last <= offsets.last }

    private fun List<EditorMarkdownBlock>.startingIn(range: LongRange,
                                                     start: (EditorMarkdownBlock) -> Long): Sequence<EditorMarkdownBlock> {
        var low = 0
        var high = size
        while (low < high) {
            val middle = low + (high - low) / 2
            if (start(this[middle]) < range.first) low = middle + 1 else high = middle
        }
        return subList(low, size).asSequence().takeWhile { start(it) <= range.last }
    }
}

@Composable private fun RustMarkdownRail(buffer: DocumentBuffer, view: RustEditorView, binding: RustFileBinding) {
    val path = buffer.file.path
    val revision = binding.contentRevision
    var exact by remember(buffer, view, path) { mutableStateOf<RustMarkdownReading?>(null) }
    var opening by remember(buffer, view, path) { mutableStateOf<RustMarkdownReading?>(null) }
    var carried by remember(buffer, view, path) { mutableStateOf<RustMarkdownReading?>(null) }
    DisposableEffect(binding, view, path) {
        binding.projectMarkdown = { changes ->
            val next = binding.contentRevision
            val previous = listOfNotNull(exact, carried, opening).firstOrNull { it.revision == next - 1 }
            val retained = previous?.previews?.retaining(previous.base, changes, view)
            val obsolete = carried
            carried = retained?.let { RustMarkdownReading(view.sourceSnapshot(), it, opening = true, revision = next) }
            obsolete?.base?.close()
        }
        onDispose {
            binding.projectMarkdown = null
            carried?.base?.close()
            carried = null
        }
    }
    LaunchedEffect(view, path) {
        if (path.substringAfterLast('.').lowercase() !in setOf("md", "markdown")) return@LaunchedEffect
        launch {
            try {
                snapshotFlow { binding.contentRevision }.collectLatest { revision ->
                    val previous = opening
                    opening = null
                    previous?.base?.close()
                    if (carried?.revision == revision) return@collectLatest
                    val base = view.sourceSnapshot()
                    try {
                        val previews = withContext(Dispatchers.Default) {
                            base.openingMarkdownBlocks().takeIf { it.isNotEmpty() }?.let(::MarkdownViewportIndex)
                        }
                        if (previews != null && buffer.file.path == path && view.sourceSnapshot().use { mounted ->
                            mounted.matches(base) && exact?.let { mounted.matches(it.base) } != true
                        }) {
                            opening = RustMarkdownReading(base, previews, opening = true, revision = revision)
                        }
                    } finally {
                        if (opening?.base !== base) base.close()
                    }
                }
            } finally {
                opening?.base?.close()
                opening = null
            }
        }
        try {
            snapshotFlow { binding.contentRevision }.collectLatest { revision ->
                val previous = exact
                if (previous != null && view.sourceSnapshot().use { it.matches(previous.base) }) return@collectLatest
                exact = null
                previous?.base?.close()
                delay(100)
                val base = view.sourceSnapshot()
                try {
                    val previews = withContext(Dispatchers.Default) { MarkdownViewportIndex(base.markdownBlocks()) }
                    if (buffer.file.path == path && view.sourceSnapshot().use { it.matches(base) }) {
                        exact = RustMarkdownReading(base, previews, opening = false, revision = revision)
                        val previousCarried = carried
                        carried = null
                        previousCarried?.base?.close()
                        val previousOpening = opening
                        opening = null
                        previousOpening?.base?.close()
                    }
                } finally {
                    if (exact?.base !== base) base.close()
                }
            }
        } finally {
            exact?.base?.close()
            exact = null
        }
    }
    val index = remember(view, exact, opening, carried, revision) {
        view.sourceSnapshot().use { current ->
            listOfNotNull(exact, carried, opening).firstOrNull { current.matches(it.base) }
        }
    } ?: return
    var visible by remember(view) { mutableStateOf<List<Pair<EditorMarkdownBlock, Int>>>(emptyList()) }
    var inline by remember(view) { mutableStateOf<List<Pair<EditorMarkdownBlock, Rect>>>(emptyList()) }
    var opened by remember(view, revision) { mutableStateOf<EditorMarkdownBlock?>(null) }
    DisposableEffect(view, index, revision) {
        fun measure() {
            val viewport = view.visibleSourceViewport(index.base)
            if (viewport == null) {
                visible = emptyList()
                inline = emptyList()
                return
            }
            visible = index.previews.railIn(viewport.lines)
                .mapNotNull { block -> view.visibleSourceLineTop(block.firstLine)?.let { block to it } }.toList()
            inline = index.previews.inlineIn(viewport.offsets).mapNotNull { block ->
                view.visibleInlineSourceRect(index.base, checkNotNull(block.inline))?.let { block to it }
            }.take(6).toList()
        }
        val observer = view.viewTreeObserver
        val scroll = ViewTreeObserver.OnScrollChangedListener { measure() }
        val layout = View.OnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> measure() }
        observer.addOnScrollChangedListener(scroll)
        view.addOnLayoutChangeListener(layout)
        measure()
        onDispose {
            if (observer.isAlive) observer.removeOnScrollChangedListener(scroll)
            view.removeOnLayoutChangeListener(layout)
        }
    }
    val density = LocalDensity.current
    val background = LocalIDEEditorPalette.current.background.toArgb()
    fun current() = view.isAttachedToWindow && buffer.file.path == path &&
        view.sourceSnapshot().use { it.matches(index.base) }
    val admitsMeasurement by rememberUpdatedState { current() }
    Box(Modifier.fillMaxSize()) {
        for ((occurrence, preview) in inline.withIndex()) key(occurrence, preview.first.equation) {
            val (block, bounds) = preview
            val equation = block.equation
            var typeset by remember { mutableStateOf(false) }
            var unavailable by remember { mutableStateOf(false) }
            if (equation != null && !unavailable) {
                val revealed = binding.previewSelection.touches(checkNotNull(block.inline))
                NativeMathView(equation, Modifier.align(AbsoluteAlignment.TopLeft)
                    .absoluteOffset { IntOffset(bounds.left, bounds.top) }
                    .width(with(density) { bounds.width().toDp() }).height(with(density) { bounds.height().toDp() })
                    .alpha(if (typeset && !revealed) 1f else 0f),
                    onReady = { if (admitsMeasurement()) typeset = true }, inlineBackground = background, inlineEditor = view,
                    onUnavailable = { unavailable = true })
            }
        }
        for ((block, y) in visible) {
            val kind = if (block.equation == null) "table" else "equation"
            Box(Modifier.align(Alignment.TopEnd).offset { IntOffset(0, y) }
                .width(26.dp).height(with(density) { view.lineHeight.toDp() })
                .semantics { contentDescription = "Preview $kind on line ${block.firstLine + 1}" }
                .clickable { if (current()) opened = block }, contentAlignment = Alignment.Center) {
                Text(if (block.equation == null) "▦" else "∑", color = MaterialTheme.colorScheme.primary)
            }
            if (opened == block) {
                Popup(Alignment.TopEnd, IntOffset(with(density) { -26.dp.roundToPx() }, y),
                    onDismissRequest = { opened = null }, properties = PopupProperties(focusable = true)) {
                    Surface(Modifier.widthIn(max = 360.dp), tonalElevation = 4.dp, shadowElevation = 8.dp) {
                        Column(Modifier.padding(8.dp)) {
                            val equation = block.equation
                            if (equation != null) {
                                var typeset by remember(index, block) { mutableStateOf(false) }
                                Box(Modifier.width(280.dp).height(115.dp), contentAlignment = Alignment.Center) {
                                    NativeMathView(equation, Modifier.fillMaxSize().alpha(if (typeset) 1f else 0f),
                                        onReady = { if (current()) typeset = true })
                                    if (!typeset) Text(equation, fontFamily = FontFamily.Monospace)
                                }
                            } else RustMarkdownGrid(block, index.opening || buffer.readOnly || buffer.saving) { cell, text ->
                                !index.opening && current() && !buffer.readOnly && !buffer.saving && view.replaceMarkdownCell(index.base, cell, text)
                            }
                            TextButton(onClick = {
                                if (current()) {
                                    view.scrollToSourceLine(block.firstLine, moveCaret = true)
                                    view.post { if (view.isAttachedToWindow) view.requestFocus() }
                                }
                                opened = null
                            }) { Text("Show $kind source") }
                        }
                    }
                }
            }
        }
    }
}

@Composable private fun RustMarkdownGrid(block: EditorMarkdownBlock, readOnly: Boolean,
    apply: (EditorMarkdownCell, String) -> Boolean,
) {
    var selected by remember(block) { mutableStateOf<EditorMarkdownCell?>(null) }
    var draft by remember(block) { mutableStateOf("") }
    var notice by remember(block) { mutableStateOf("") }
    Box(Modifier.width(320.dp).horizontalScroll(rememberScrollState())) {
        LazyColumn(Modifier.heightIn(max = 180.dp)) {
            items(block.rows.size) { row ->
                Row {
                    TableRowLabel("${row + 1}")
                    block.rows[row].forEach { cell ->
                        val width = Modifier.width(100.dp)
                        if (row == 0 || readOnly || cell.start == null) Text(cell.text, width.padding(8.dp))
                        else TextButton(modifier = width, onClick = { selected = cell; draft = cell.text; notice = "" }) {
                            Text(cell.text)
                        }
                    }
                }
            }
        }
    }
    selected?.let { cell ->
        OutlinedTextField(draft, { draft = it }, Modifier.fillMaxWidth(), singleLine = true, label = { Text("Cell value") })
        TextButton(onClick = {
            if (draft == cell.text || apply(cell, draft)) selected = null
            else notice = "Enter a plain value or show source to edit Markdown."
        }) { Text("Apply cell edit") }
    }
    if (notice.isNotEmpty()) Text(notice, color = MaterialTheme.colorScheme.error)
}
</ui:copy>

The guard reads the current permission and draft before admitting a native
edit. Apply a committed delta through the existing workspace edit path so
revision checks, drafts and Save observe it. Reviewed workspace commands deliver their exact ranges to the mounted Rust
surface when its previous text matches the reviewed source. Rust records the
ranges as a single transaction and reports inverse ranges together when the
user presses Undo. The ordinary snapshot observer still synchronizes model
replacements that did not come through the reviewed edit path.
When the drafts agree, the status bar gets the caret location from Rust's
line index instead of scanning the text above the caret. During a source
change the workspace can still compute the position from its own draft.
The floating Find panel uses the mounted snapshot for navigation and replay.
A text change invalidates the result. Selection and scroll changes alone keep
it usable. Before applying an edit, the mount checks workspace authority and
the editor independently verifies its revision and composition state. The
pairing adapter reads through the caret row and tracked closers in the
retained source. It submits a single replacement with the directed result
selection. A skipped closer needs only the snapshot-bound selection call.

<ui:copy id="android-rust-source-binding">

private class RustWorkspaceDraft(
    val document: EditorBuffer,
    val journal: RustEditorView.SourceHistory,
) : RetainedSourceDraft {
    var view: RustEditorView? = null

    override val length: Int get() = document.snapshot().use { it.length.toInt() }
    override val modified get() = !journal.isAtSavedPosition
    override fun read(): String = document.snapshot().use { checkNotNull(it.read(0, it.length)) }
    override suspend fun captureForSave(): String = document.snapshot().use { snapshot ->
        withContext(Dispatchers.Default) { checkNotNull(snapshot.read(0, snapshot.length)) }
    }
    override fun markSaved() { journal.markSavedPosition() }

    override fun matches(expected: String): Boolean = document.snapshot().use { snapshot ->
        if (snapshot.length != expected.length.toLong()) return false
        var start = 0
        while (start < expected.length) {
            var end = minOf(start + 8192, expected.length)
            val chunk = snapshot.read(start.toLong(), end.toLong())
                ?: snapshot.read(start.toLong(), (--end).toLong()) ?: return false
            if (!expected.regionMatches(start, chunk, 0, chunk.length)) return false
            start = end
        }
        true
    }

    override fun select(selection: TextRange): Boolean {
        val mounted = view ?: return false
        return mounted.sourceSnapshot().use { mounted.selectSource(it, selection.asSourceSelection()) }
    }

    override val canUndo get() = view?.canUndoSource() == true
    override val canRedo get() = view?.canRedoSource() == true
    override fun undo() = view?.undoSource() == true
    override fun redo() = view?.redoSource() == true

    override fun apply(edits: List<NativeSourceEdit>, selection: TextRange?): Boolean {
        val mounted = view ?: return false
        val replacements = edits.map { SourceReplacement(it.from.toLong(), it.to.toLong(), it.text) }
        return mounted.sourceSnapshot().use { mounted.replaceSourceMany(it, replacements, selection?.asSourceSelection()) }
    }
    override fun close() {
        view = null
        document.close()
    }
}

private class WorkspaceRoomAddress(
    val engine: Engine, val file: FileNode, val guard: String, val saved: String,
    private val root: String, private val workspace: String, private val owner: () -> Boolean,
) {
    val endpoint = engine.origin.resolve("/api/ws?doc=doc:" +
        java.net.URLEncoder.encode(checkNotNull(file.docID), "UTF-8")).toString().replaceFirst("http", "ws")

    fun current(buffer: DocumentBuffer): Boolean =
        owner() && buffer.file === file && !buffer.readOnly && !buffer.resourceDeleted &&
            engine.sourceRootAddress == root && engine.sourceWorkspaceID == workspace

    companion object {
        fun capture(buffer: DocumentBuffer, engine: Engine?, owner: () -> Boolean): WorkspaceRoomAddress? {
            val server = engine ?: return null
            val file = buffer.file
            val root = server.sourceRootAddress ?: return null
            val workspace = server.sourceWorkspaceID ?: return null
            val guard = buffer.saveGuard ?: return null
            if (!owner() || buffer.readOnly || buffer.dirty || buffer.isUntitledDraft ||
                buffer.retainedDraft != null || file.docID == null
            ) return null
            return WorkspaceRoomAddress(server, file, guard, buffer.base, root, workspace, owner)
        }
    }
}

private class RustWorkspaceRoom(
    private val buffer: DocumentBuffer,
    private val address: WorkspaceRoomAddress,
    preview: ByteArray? = null,
    mountedPreview: Pair<RustEditorView, org.hickorydocs.editor.EditorSnapshot>? = null,
) : WorkspaceLiveSource {
    val room = if (mountedPreview == null) EditorRoom(address.endpoint, preview, ::changed)
        else checkNotNull(EditorRoom.adoptingSavedSource(address.endpoint, mountedPreview.first, mountedPreview.second, ::changed))
    init { room.sourceIsCurrent = ::current }
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var mounted: RustEditorView? = null
    private var opening: Job? = null
    private var confirmation: Job? = null
    private var validated = false
    private var closed = false
    private var confirmationTicket = 0L

    fun current(): Boolean = !closed && buffer.liveSource === this && address.current(buffer)

    fun attach(editor: RustEditorView, changedSource: () -> Unit) {
        if (!current()) { retire(); return }
        mounted = editor
        room.onRemoteSourceChange = changedSource
        if (validated) { room.attach(editor); return }
        opening?.cancel()
        opening = scope.launch {
            val reply = readSaved()
            if (!current() || mounted !== editor) return@launch
            if (reply?.saveGuard != address.guard || reply.content != address.saved ||
                buffer.saveGuard != address.guard || buffer.text != address.saved
            ) {
                retire()
                return@launch
            }
            validated = true
            room.attach(editor)
        }
    }

    fun detach(editor: RustEditorView?) {
        if (editor == null || mounted !== editor) return
        mounted = null
        opening?.cancel()
        room.detach(editor)
    }

    private fun changed(state: EditorRoom.State) {
        if (!current()) return
        when (state) {
            EditorRoom.State.CONNECTING -> buffer.liveSourceStatus = "Live room · connecting"
            EditorRoom.State.SYNCED -> sourceChanged()
            EditorRoom.State.OFFLINE -> {
                confirmation?.cancel()
                buffer.liveSourceStatus = if (buffer.dirty) "Live room · offline draft" else "Live room · offline"
            }
            EditorRoom.State.PREVIEW_CONFLICT -> buffer.liveSourceStatus = "Live room · saved source changed"
            EditorRoom.State.FAILED, EditorRoom.State.CLOSED -> buffer.liveSourceStatus = "Live room · reload source"
        }
    }

    fun sourceChanged() {
        if (!current()) { retire(); return }
        confirmation?.cancel()
        if (room.state != EditorRoom.State.SYNCED) {
            buffer.liveSourceStatus = "Live room · offline draft"
            return
        }
        if (!buffer.dirty) { buffer.liveSourceStatus = "Live room · saved"; return }
        buffer.liveSourceStatus = "Live room · saving…"
        confirmation = scope.launch {
            delay(400)
            confirm(address.engine, explicit = false)
        }
    }

    override suspend fun confirmSaved(engine: Engine) {
        confirmation?.cancel()
        confirm(engine, explicit = true)
    }

    private suspend fun confirm(engine: Engine, explicit: Boolean) {
        if (!current() || engine !== address.engine || room.state != EditorRoom.State.SYNCED) {
            if (explicit) buffer.error = "The live room is unavailable. Your draft remains in this editor."
            return
        }
        val ticket = ++confirmationTicket
        val draft = buffer.text
        val previousGuard = buffer.saveGuard
        repeat(8) {
            val saved = readSaved()
            if (!current() || room.state != EditorRoom.State.SYNCED || ticket != confirmationTicket ||
                buffer.text != draft || buffer.saveGuard != previousGuard
            ) return
            if (saved?.content == draft && saved.saveGuard != null) {
                buffer.base = draft
                buffer.hash = saved.hash
                buffer.saveGuard = saved.saveGuard
                buffer.saveGuardReason = null
                buffer.error = ""
                buffer.liveSourceStatus = "Live room · saved"
                return
            }
            delay(400)
        }
        buffer.liveSourceStatus = "Live room · save unconfirmed"
        if (explicit) buffer.error = "The saved bytes have not been confirmed. Your draft remains in this editor."
    }

    private suspend fun readSaved(): FileText? = try {
        address.engine.file(address.file)
    } catch (cancelled: CancellationException) {
        throw cancelled
    } catch (_: Exception) {
        null
    }

    fun retire() {
        if (closed) return
        if (buffer.liveSource === this) buffer.liveSourceStatus = "Live room · reload source"
        close()
    }

    override fun close() {
        if (closed) return
        closed = true
        mounted = null
        scope.cancel()
        room.close()
    }
}

private class RustFileBinding(private val buffer: DocumentBuffer, private var awaitingStartupRoom: Boolean) : MountedSourceHistory {
    private var document: EditorBuffer? = null
    private var retained: RustWorkspaceDraft? = null
    private var live: RustWorkspaceRoom? = null
    private var view: RustEditorView? = null
    private var mirror = ""
    private var workspaceText: CharSequence? = null
    private var workspaceSelection = TextRange.Zero
    private var synchronizing = false
    private val sourcePairs = AndroidSourcePairs()
    var projectMarkdown: ((List<SourceChange>) -> Unit)? = null
    var contentRevision by mutableStateOf(0L)
        private set
    var previewSelection by mutableStateOf(SourceSelection(0, 0))
        private set

    fun confirmedSnapshot(editor: RustEditorView): EditorSnapshot? =
        editor.takeIf { it === view && currentText() }?.sourceSnapshot()

    fun presentAuthorship(editor: RustEditorView, reading: RecordedAuthorship?, color: Int) {
        if (editor !== view || !currentText()) return
        editor.sourceSnapshot().use { source ->
            editor.presentAuthorship(source, reading?.ranges.orEmpty().map { it.first.toLong()..it.last.toLong() }, color)
        }
    }

    fun presentSecondarySelections(editor: RustEditorView, primary: TextRange, ranges: List<NativeSourceEdit>) {
        if (editor !== view || !currentText() || primary != buffer.sourceSelection || ranges != buffer.multiRanges) return
        val first = ranges.firstOrNull()
        val secondary = if (first != null && first.from == primary.min && first.to == primary.max &&
            editor.sourceSelection().asTextRange() == primary && buffer.matchesSource(buffer.multiSource)) {
            ranges.drop(1).map { SourceSelection(it.from.toLong(), it.to.toLong()) }
        } else emptyList()
        editor.sourceSnapshot().use { editor.presentSecondarySelections(it, secondary) }
    }

    fun captureFind(): MountedFindSnapshot? {
        val editor = view ?: return null
        if (!currentText()) return null
        val base = editor.sourceSnapshot()
        val path = buffer.file.path
        return object : MountedFindSnapshot {
            override fun read(): String? = base.read(0, base.length)
            override fun current(): Boolean =
                view === editor && buffer.file.path == path && currentText() &&
                    editor.sourceSnapshot().use { it.matches(base) }

            override suspend fun search(request: NativeSearchRequest): NativeSearchResult {
                if (request.query.isEmpty() || !request.query.isWellFormedUtf16()) return NativeSearchResult()
                if (request.regex) {
                    val text = read() ?: return NativeSearchResult(error = "Could not read the current source.")
                    return nativeSearch(request.copy(source = text))
                }
                return searchLiteralWindows(base.length.toInt(), request, base::utf16Boundary,
                    { start, end -> base.read(start.toLong(), end.toLong()) }, base::literalMatches)
            }

            override fun selection(): TextRange = editor.sourceSelection().asTextRange()

            override fun select(match: NativeSourceEdit): Boolean {
                if (!current() || buffer.state.composition != null) return false
                val selection = SourceSelection(match.from.toLong(), match.to.toLong())
                if (!editor.selectSource(base, selection)) return false
                buffer.clearMulti()
                buffer.clearFolds()
                return true
            }

            override fun replace(matches: List<NativeSourceEdit>): Boolean {
                if (!current() || buffer.readOnly || buffer.saving || buffer.state.composition != null) return false
                val replacements = matches.map { SourceReplacement(it.from.toLong(), it.to.toLong(), it.text) }
                return editor.replaceSourceMany(base, replacements)
            }

            override fun close() = base.close()
        }
    }

    fun open(initial: CharSequence, source: String, opened: EditorBuffer, room: RustWorkspaceRoom? = null) {
        workspaceText = initial
        mirror = source
        document = opened
        live = room
    }

    fun resume(draft: RustWorkspaceDraft) {
        retained = draft
        document = draft.document
    }

    fun mount(editor: RustEditorView) {
        view = editor
        editor.admitReplicaHistoryReplay = {
            editor === view && live?.current() == true && !buffer.readOnly && !buffer.saving &&
                buffer.state.composition == null && currentText()
        }
        editor.onReplicaHistoryReplay = ::replicaChanged
        live?.attach(editor, ::replicaChanged)
        retained?.let { draft ->
            draft.view = editor
            check(editor.restoreSourceHistory(draft.journal))
            editor.sourceSnapshot().use { editor.selectSource(it, buffer.sourceSelection.asSourceSelection()) }
        }
        previewSelection = editor.sourceSelection()
    }

    fun joinAfterStartup(editor: RustEditorView, engine: Engine?, owner: () -> Boolean) {
        if (!awaitingStartupRoom || engine == null || editor !== view || buffer.startupObservation) return
        awaitingStartupRoom = false
        if (live != null || mirror != buffer.base || !currentText()) return
        val address = WorkspaceRoomAddress.capture(buffer, engine, owner) ?: return
        val candidate = editor.sourceSnapshot().use { exact ->
            runCatching { RustWorkspaceRoom(buffer, address, mountedPreview = editor to exact) }.getOrNull()
        } ?: return
        live = candidate
        buffer.liveSource = candidate
        buffer.liveSourceStatus = "Live room · checking saved source"
        candidate.attach(editor, ::replicaChanged)
    }

    fun close() {
        live?.detach(view)
        view?.onSourceSelectionChange = null
        view?.onSourceTransaction = null
        view?.onTypedSourceInsertion = null
        view?.handleSourceKeyDown = null
        view?.commitSelectionInput = null
        view?.deleteSelectionInput = null
        view?.onNativeCompositionStart = null
        view?.onSourceSelectionGroupChange = null
        view?.admitReplicaHistoryReplay = { false }
        view?.onReplicaHistoryReplay = null
        if (retained?.view === view) retained?.view = null
        view = null
        if (retained == null && live == null) document?.close()
        live = null
        retained = null
        document = null
    }

    private fun currentText(): Boolean {
        val draft = retained
        return if (draft != null) buffer.retainedDraft === draft && view != null && draft.view === view
            else buffer.retainedDraft == null && (buffer.state.text === workspaceText || buffer.text == mirror)
    }

    // Read through the current row and any tracked closer, including when the
    // workspace draft only has a retained snapshot. Writes use that same base.
    fun pairInput(text: String?, rules: SimpleEnterRules?, typed: () -> Unit): Boolean? {
        val editor = view ?: return null
        if (rules == null || !sourcePairs.mayHandle(text) || buffer.readOnly || buffer.saving ||
            buffer.resourceDeleted || buffer.snippets.isActive || buffer.state.composition != null || !currentText()) return null
        val selection = buffer.sourceSelection
        if (selection != editor.sourceSelection().asTextRange()) return null
        return editor.sourceSnapshot().use { base ->
            val limit = (rules.maxContext + rules.maxLine).toLong()
            val wanted = minOf(base.length, limit, maxOf(
                sourcePairs.trackedPrefixUnits.toLong(), selection.max.toLong() + rules.maxLine + 2,
            ))
            if (selection.max > wanted || sourcePairs.trackedPrefixUnits > wanted) return@use null
            val source = base.read(0, wanted) ?: (wanted.takeIf { it > 0 }?.let { base.read(0, it - 1) })
                ?: return@use null
            if (selection.max > source.length || sourcePairs.trackedPrefixUnits > source.length ||
                (base.length > source.length && source.indexOf('\n', selection.max) < 0)) return@use null
            val from = if (text == null && selection.collapsed) {
                if (selection.min == 0) return@use null
                Character.offsetByCodePoints(source, selection.min, -1)
            } else selection.min
            val proposal = sourcePairs.prepare(source, buffer.file.path, selection,
                NativeSourceEdit(from, selection.max, text.orEmpty()), rules) ?: return@use null
            val result = proposal.selection.asSourceSelection()
            val edit = proposal.edit
            val applied = if (edit == null) editor.selectSource(base, result) else editor.replaceSourceMany(
                base, listOf(SourceReplacement(edit.from.toLong(), edit.to.toLong(), edit.text)), result,
            )
            if (!applied) {
                sourcePairs.clear()
                return@use null
            }
            if (edit != null && text != null && proposal.selection.collapsed) typed()
            true
        }
    }

    fun sourcePosition(offset: Int): Pair<Long, Long>? {
        val mounted = view ?: return null
        if (!currentText()) return null
        return mounted.sourcePosition(offset.toLong())
    }

    fun admit(change: SourceChange): Boolean {
        if (live?.current() == false) return false
        if (synchronizing) return true
        if (awaitingStartupRoom) return false
        if (view == null || buffer.readOnly || buffer.saving || buffer.state.composition != null || !currentText()) return false
        if (retained != null) return true
        val matches = change.start in 0..mirror.length.toLong() &&
            mirror.regionMatches(change.start.toInt(), change.removed, 0, change.removed.length)
        if (matches && mirror.length > 8 * 1024 * 1024 && mirror == buffer.base) view?.markCurrentSourceSaved()
        return matches
    }

    fun changed(change: SourceChange) = changedMany(listOf(change))

    fun changedMany(changes: List<SourceChange>) {
        if (synchronizing) return
        contentRevision++
        projectMarkdown?.invoke(changes)
        val mounted = checkNotNull(view)
        val selection = mounted.sourceSelection().asTextRange()
        if (retained != null || mirror.length > 8 * 1024 * 1024) {
            val draft = retained ?: RustWorkspaceDraft(checkNotNull(document), mounted.retainSourceHistory()).also {
                it.view = mounted
                retained = it
            }
            buffer.recordRetainedDraft(draft, selection)
            return
        }
        val edits = changes.map {
            val start = it.start.toInt()
            NativeSourceEdit(start, start + it.removed.length, it.inserted)
        }
        check(buffer.applySourceEdits(edits, mirror, selection, fromMountedEditor = true))
        rememberWorkspaceState()
        live?.sourceChanged()
    }

    private fun replicaChanged() {
        val editor = view ?: return
        val room = live ?: return
        if (!room.current() || !currentText()) { room.retire(); return }
        val next = editor.sourceSnapshot().use { it.read(0, it.length) } ?: return
        val selection = editor.sourceSelection().asTextRange()
        contentRevision++
        if (next == mirror) return
        if (!buffer.applySourceEdits(listOf(NativeSourceEdit(0, mirror.length, next)),
                mirror, selection, fromMountedEditor = true)
        ) { room.retire(); return }
        rememberWorkspaceState()
        room.sourceChanged()
    }

    fun workspaceEdited(source: String, edits: List<NativeSourceEdit>, selection: TextRange) {
        val editor = view ?: return
        if (synchronizing || source != mirror) return
        val replacements = edits.sortedBy { it.from }.map {
            SourceReplacement(it.from.toLong(), it.to.toLong(), it.text)
        }
        synchronizing = true
        try {
            val target = selection.asSourceSelection()
            if (!editor.sourceSnapshot().use { editor.replaceSourceMany(it, replacements, target) }) return
            contentRevision++
            projectMarkdown?.invoke(edits.map { edit ->
                SourceChange(edit.from.toLong(), source.substring(edit.from, edit.to), edit.text)
            }.sortedBy { it.start })
            rememberWorkspaceState()
            live?.sourceChanged()
            workspaceSelection = editor.sourceSelection().asTextRange()
        } finally {
            synchronizing = false
        }
    }

    private fun rememberWorkspaceState() {
        mirror = buffer.text
        workspaceText = buffer.state.text
        workspaceSelection = buffer.state.selection
    }

    fun selectionChanged(selection: SourceSelection) {
        previewSelection = selection
        if (synchronizing || !currentText()) return
        val next = selection.asTextRange()
        if (retained == null && workspaceSelection != buffer.state.selection) return
        val primary = buffer.multiRanges.firstOrNull()
        if (!buffer.applyingMulti && primary != null && (primary.from != next.min || primary.to != next.max)) {
            buffer.clearMulti()
            view?.let { presentSecondarySelections(it, buffer.sourceSelection, emptyList()) }
        }
        if (retained != null) {
            buffer.recordRetainedSelection(next)
            return
        }
        if (next == workspaceSelection || next.max > mirror.length) return
        buffer.state.edit { this.selection = next }
        buffer.advanceSourceRevision()
        workspaceSelection = next
        workspaceText = buffer.state.text
    }

    fun selectWorkspaceRange(selection: TextRange, expected: String): Boolean {
        val editor = view ?: return false
        if (synchronizing || !currentText() || expected != mirror) return false
        synchronizing = true
        try {
            if (!editor.sourceSnapshot().use { editor.selectSource(it, selection.asSourceSelection()) }) return false
            workspaceSelection = selection
            return true
        } finally {
            synchronizing = false
        }
    }

    fun replaceSelections(replacement: String): Boolean {
        val editor = view ?: return false
        if (synchronizing || !currentText() || !replacement.isWellFormedUtf16() ||
            editor.sourceSelection().asTextRange() != buffer.sourceSelection) return false
        val plan = buffer.prepareMultipleReplacement(replacement) ?: return false
        val primary = buffer.multiRanges.first()
        val selected = buffer.sourceSelection
        if (selected.min != primary.from || selected.max != primary.to) return false
        val replacements = plan.edits.map { SourceReplacement(it.from.toLong(), it.to.toLong(), it.text) }
        buffer.applyingMulti = true
        try {
            if (!editor.sourceSnapshot().use { editor.replaceSourceSelections(it, replacements) }) return false
            buffer.finishMultipleReplacement(plan.carets)
            return true
        } finally {
            buffer.applyingMulti = false
        }
    }

    fun deleteSelections(backward: Boolean): Boolean {
        val editor = view ?: return false
        val group = buffer.multiRanges
        val selected = buffer.sourceSelection
        val primary = editor.sourceSelection()
        if (synchronizing || buffer.readOnly || buffer.saving || buffer.state.composition != null ||
            !currentText() || !buffer.matchesSource(buffer.multiSource) || group.size < 2 ||
            primary.asTextRange() != selected || group.first().from != selected.min ||
            group.first().to != selected.max) return false
        val selections = listOf(primary) + group.drop(1).map { SourceSelection(it.from.toLong(), it.to.toLong()) }
        return editor.sourceSnapshot().use { editor.deleteSourceSelections(it, selections, backward) }
    }

    fun restoreSelectionGroup(group: List<SourceSelection>) {
        if (synchronizing || buffer.applyingMulti || group.isEmpty() || !currentText() ||
            group.first().asTextRange() != buffer.sourceSelection) return
        if (group.size == 1) {
            buffer.clearMulti()
            return
        }
        buffer.multiSource = buffer.text
        buffer.multiRanges = group.map { selection ->
            val range = selection.asTextRange()
            NativeSourceEdit(range.min, range.max, "")
        }
    }

    override fun canReplay(undo: Boolean): Boolean {
        val editor = view ?: return false
        if (buffer.readOnly || buffer.saving || !currentText()) return false
        return if (undo) editor.canUndoSource() else editor.canRedoSource()
    }

    override fun replay(undo: Boolean): Boolean {
        val editor = view ?: return false
        if (!canReplay(undo)) return false
        return if (undo) editor.undoSource() else editor.redoSource()
    }

    fun synchronize(editor: RustEditorView, source: CharSequence, selection: TextRange): Boolean {
        if (editor !== view) return false
        if (retained != null) return currentText()
        val next = if (source === workspaceText) mirror else source.toString()
        if (next != mirror) {
            live?.let { it.retire(); return false }
            val top = editor.firstVisibleSourceLine
            val inset = editor.firstVisibleSourceLineInset
            synchronizing = true
            val applied = try {
                editor.sourceSnapshot().use { editor.replaceSource(it, 0, it.length, next) }
            } finally {
                synchronizing = false
            }
            if (!applied) return false
            contentRevision++
            mirror = next
            if (!editor.sourceSnapshot().use { editor.selectSource(it, selection.asSourceSelection()) }) return false
            editor.scrollToSourceLine(top, inset = inset)
        } else if (selection != workspaceSelection) {
            if (!editor.sourceSnapshot().use { editor.selectSource(it, selection.asSourceSelection()) }) return false
        }
        workspaceText = source
        workspaceSelection = selection
        return true
    }
}

// Validate the source offsets without allocating a second encoded copy.
private fun String.isWellFormedUtf16(): Boolean {
    var index = 0
    while (index < length) {
        val unit = this[index++]
        if (unit.isLowSurrogate()) return false
        if (unit.isHighSurrogate()) {
            if (index == length || !this[index].isLowSurrogate()) return false
            index += 1
        }
    }
    return true
}

private fun SourceSelection.asTextRange() = TextRange(anchor.toInt(), caret.toInt())
private fun TextRange.asSourceSelection() = SourceSelection(start.toLong(), end.toLong())
</ui:copy>

Build with the staged JNI directory described in the
[Android editor library](../mechanisms/crates/hick-editor/android-host.md).

```sh
ORG_GRADLE_PROJECT_editorJniDir="$PWD/target/editor-android/jni" just simple-dev android
```

Open a writable source in the running app, type in its source pane and use
the File menu or Ctrl+S. A changed save guard still refuses publication in
the workspace layer. The opt-in surface currently presents source text.
Inline widgets, find controls and debugger gutter overlays still use the
ordinary Compose editor.

<ui:file path="apps/android-simple/app/src/standardEditor/kotlin/com/hickorydocs/simple/WorkspaceFileEditor.kt"><ui:paste select="#android-standard-source-mount"/></ui:file>
<ui:file path="apps/android-simple/app/src/rustEditor/kotlin/com/hickorydocs/simple/WorkspaceFileEditor.kt"><ui:paste select="#android-rust-source-mount"/><ui:paste select="#android-rust-source-binding"/></ui:file>
</ui:doc>
