using System.Globalization;
using System.Runtime.InteropServices;
using System.Text.Json;
#if HICK_EDITOR_WEBVIEW2
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;
#endif

namespace Hickory.Editor;

/// <summary>A native WinForms editor with a Rust-owned source document.</summary>
public sealed class HickoryEditor : UserControl
{
    private const int Overscan = 24;
    private readonly EditorBuffer buffer;
    private readonly EditHistory history = new();
    private LinkedState? linked;
    private SourceSelectionGroup? sourceSelections;
    private Occurrence[] occurrences = [];
    private Occurrence[] delimiters = [];
    private EditorBuffer.Snapshot? occurrenceSource;
    private long occurrenceCaret;
    private EditorBuffer.Snapshot snapshot;
    private readonly NativeText input;
    private readonly VScrollBar scroll = new() { Dock = DockStyle.Right };
    private TextWindow window;
    private WindowSelection? parked;
    private LocalSpan? previousSelection;
    private bool previousSelectionBackward;
    private int editDirection;
    private bool installing;
    private bool deferredViewport;
    private WindowSelection? pendingProjectionSelection;
    private SoftWrap wrapping;
    private EditorBuffer.Snapshot? codeWrapRevision;
    private CodeWrapHandle? codeWrapIndex;
    private bool codeWrapPending;
    private int generation;
    private long workspaceEpoch;
    private FindPanel? findPanel;

    // The host can supply workspace chrome while RichEdit still owns input.
    public void SetSourceColors(Color background, Color foreground, int[]? semantic = null)
    {
        input.BackColor = background;
        input.ForeColor = foreground;
        semanticPalette = semantic is { Length: 7 } ? semantic : [];
        PaintSourceColors();
    }

    private EditorBuffer.Snapshot? authorshipSnapshot;
    private IReadOnlyList<SourceSpan> authorshipRanges = [];
    private bool paintedSourceColors;
    private static readonly Font SerifProse = new("Georgia", 10f);
    private static readonly Font SansProse = new("Segoe UI", 10f);
    private Font? proseFont;
    private EditorBuffer.Snapshot? typographySnapshot;
    private SourceSpan[] literalRanges = [];

    public void SetMarkdownProseFont(bool sans)
    {
        if (!markdownEnabled) return;
        var font = sans ? SansProse : SerifProse;
        if (font == proseFont) return;
        proseFont = font;
        PaintSourceColors();
    }
    private bool deferredSourceColors;
    private EditorBuffer.Snapshot? semanticSnapshot;
    private (SourceSpan Span, int Slot)[] semanticRanges = [];
    private int[] semanticPalette = [];
    private EditorBuffer.Snapshot? inlaySnapshot;
    private InlayHint[] inlayHints = [];
    private EditorBuffer.Snapshot? diagnosticSnapshot;
    private Diagnostic[] diagnostics = [];

    private EditorBuffer.Snapshot? fileReferenceSnapshot;
    private SourceSpan[] fileReferences = [];
    public event Action<long>? FileReferenceRequested;

    public void PresentFileReferences(long revision, long[][] ranges)
    {
        if (revision != WorkspaceRevision || ranges.Length > 4096) return;
        var result = new List<SourceSpan>(ranges.Length);
        long previous = 0;
        foreach (var pair in ranges)
        {
            if (pair is not { Length: 2 } || pair[0] < previous || pair[1] <= pair[0] ||
                snapshot.LineAt(pair[0]) is not { } line || snapshot.LineAt(pair[1]) != line) return;
            result.Add(new SourceSpan(pair[0], pair[1]));
            previous = pair[1];
        }
        fileReferenceSnapshot = result.Count == 0 ? null : snapshot;
        fileReferences = result.ToArray();
        input.Invalidate();
    }

    private bool FollowFileReference(long offset)
    {
        if (fileReferenceSnapshot != snapshot || !fileReferences.Any(span => span.Start <= offset && offset < span.End)) return false;
        FileReferenceRequested?.Invoke(offset);
        return true;
    }

    public sealed record Diagnostic(long From, long To, int Severity, string Message);

    /// <summary>Retain a positioned provider report only for the current RichEdit draft.</summary>
    public void PresentDiagnostics(long revision, Diagnostic[] marks)
    {
        if (revision != WorkspaceRevision || marks.Length > 4096) return;
        foreach (var mark in marks)
            if (mark?.Message is not { Length: > 0 and <= 2048 } || mark.From > mark.To ||
                mark.Severity is < 1 or > 4 || snapshot.LineAt(mark.From) is null || snapshot.LineAt(mark.To) is null ||
                snapshot.SplitsCrlf(mark.From) || snapshot.SplitsCrlf(mark.To)) return;
        diagnosticSnapshot = marks.Length == 0 ? null : snapshot;
        diagnostics = marks.OrderBy(mark => mark.From).ToArray();
        input.HideDiagnosticTooltip();
        input.Invalidate();
    }

    /// <summary>Draw labels after visible source rows without changing the RichEdit document.</summary>
    public sealed record InlayHint(long End, string Label);

    public void PresentInlayHints(long revision, InlayHint[] hints)
    {
        if (revision != WorkspaceRevision || hints.Length > 512) return;
        foreach (var hint in hints)
            if (hint?.Label is not { Length: > 0 and <= 320 } ||
                snapshot.LineAt(hint.End) is null || snapshot.SplitsCrlf(hint.End)) return;
        inlaySnapshot = hints.Length == 0 ? null : snapshot;
        inlayHints = hints;
        input.Invalidate();
    }

    /// <summary>Install display ranges for the current source without rewriting the RichEdit text.</summary>
    public void PresentAuthorship(long[][] rows)
    {
        var ranges = new List<SourceSpan>(rows.Length);
        long previous = 0;
        foreach (var row in rows)
        {
            if (row is not { Length: 2 } || row[0] < previous || row[0] >= row[1] || row[1] > snapshot.Length) return;
            ranges.Add(new SourceSpan(row[0], row[1]));
            previous = row[1];
        }
        authorshipSnapshot = ranges.Count == 0 ? null : snapshot;
        authorshipRanges = ranges;
        PaintSourceColors();
    }

    public void PresentSemanticColors(long revision, long[][] rows)
    {
        if (revision != WorkspaceRevision || rows.Length > 200_000) return;
        var ranges = new (SourceSpan Span, int Slot)[rows.Length];
        long through = 0;
        for (var i = 0; i < rows.Length; i++)
        {
            var row = rows[i];
            if (row is not { Length: 3 } || row[0] < through || row[1] <= row[0] || row[2] is < 0 or > 6 ||
                snapshot.LineAt(row[0]) is null || snapshot.LineAt(row[1]) is null) return;
            ranges[i] = (new SourceSpan(row[0], row[1]), (int)row[2]);
            through = row[1];
        }
        semanticRanges = ranges;
        semanticSnapshot = rows.Length > 0 ? snapshot : null;
        PaintSourceColors();
    }

    private void PaintSourceColors()
    {
        if (input.Composing) { deferredSourceColors = true; return; }
        deferredSourceColors = false;
        if (diagnosticSnapshot is not null && diagnosticSnapshot != snapshot)
        {
            diagnosticSnapshot = null;
            diagnostics = [];
            input.HideDiagnosticTooltip();
            input.Invalidate();
        }
        if (inlaySnapshot is not null && inlaySnapshot != snapshot)
        {
            inlaySnapshot = null;
            inlayHints = [];
            input.Invalidate();
        }
        if (!input.IsHandleCreated || input.TextLength == 0) return;
        var current = authorshipSnapshot == snapshot && !SystemInformation.HighContrast;
        var semantic = semanticSnapshot == snapshot && !SystemInformation.HighContrast && semanticPalette.Length == 7;
        if (!paintedSourceColors && !current && !semantic && proseFont is null) return;
        var previous = installing;
        installing = true;
        try
        {
            var foreground = input.ForeColor;
            var background = input.BackColor;
            static int Fade(int from, int to) => (int)Math.Round(from * .76 + to * .24);
            Color Mute(Color color) => Color.FromArgb(Fade(color.R, background.R), Fade(color.G, background.G), Fade(color.B, background.B));
            var faded = Mute(foreground);
            var stop = window.Source(window.Text.Length);
            var authors = new List<LocalSpan>();
            var parts = new List<(int Start, int Length, Color Color)>();
            if (current)
            {
                foreach (var span in authorshipRanges)
                {
                    if (span.End <= window.Start) continue;
                    if (span.Start >= stop) break;
                    if (window.Local(Math.Max(window.Start, span.Start)) is int from &&
                        window.Local(Math.Min(stop, span.End), true) is int to && from < to)
                    {
                        authors.Add(new LocalSpan(from, to));
                        parts.Add((from, to - from, faded));
                    }
                }
            }
            if (semantic)
            {
                var author = 0;
                foreach (var (span, slot) in semanticRanges)
                {
                    if (span.End <= window.Start) continue;
                    if (span.Start >= stop) break;
                    var rgb = semanticPalette[slot];
                    if (rgb is < 0 or > 0xffffff || window.Local(Math.Max(window.Start, span.Start)) is not int from ||
                        window.Local(Math.Min(stop, span.End), true) is not int to || from >= to) continue;
                    var color = Color.FromArgb(unchecked((int)0xff000000) | rgb);
                    var muted = Mute(color);
                    while (author < authors.Count && authors[author].End <= from) author++;
                    while (author < authors.Count && authors[author].Start < to)
                    {
                        var covered = authors[author];
                        if (from < covered.Start) parts.Add((from, covered.Start - from, color));
                        var shaded = Math.Max(from, covered.Start);
                        from = Math.Min(to, covered.End);
                        parts.Add((shaded, from - shaded, muted));
                        if (from == to) break;
                        author++;
                    }
                    if (from < to) parts.Add((from, to - from, color));
                }
            }
            var literals = new List<LocalSpan>();
            if (typographySnapshot == snapshot)
            {
                foreach (var range in literalRanges)
                {
                    if (range.End <= window.Start) continue;
                    if (range.Start >= stop) break;
                    if (window.Local(Math.Max(window.Start, range.Start)) is int from &&
                        window.Local(Math.Min(stop, range.End), true) is int to && from < to)
                        literals.Add(new LocalSpan(from, to));
                }
            }
            input.PaintSourceColors(parts, proseFont, literals);
            paintedSourceColors = parts.Count != 0;
        }
        finally { installing = previous; }
    }

    public HickoryEditor(byte[] utf8) : this(new EditorBuffer(utf8)) { }

    /// <summary>Index source off the UI thread, then mount it on the owning WinForms thread.</summary>
    public static PreparedSource PrepareSource(byte[] utf8, uint? replicaClient = null) =>
        new(replicaClient is uint client ? new EditorBuffer(client, utf8) : new EditorBuffer(utf8));

    public sealed class PreparedSource : IDisposable
    {
        private EditorBuffer? source;

        internal PreparedSource(EditorBuffer source) => this.source = source;

        /// <summary>Transfer the prepared document into a control on the UI thread.</summary>
        public HickoryEditor Mount()
        {
            var owned = Interlocked.Exchange(ref source, null) ??
                throw new ObjectDisposedException(nameof(PreparedSource));
            try { return new HickoryEditor(owned); }
            catch { owned.Dispose(); throw; }
        }

        public void Dispose() => Interlocked.Exchange(ref source, null)?.Dispose();
    }

    /// <summary>Open an empty replica owned by the WinForms UI thread.</summary>
    public static HickoryEditor CreateReplica(uint clientId) => new(new EditorBuffer(clientId));

    /// <summary>Show saved UTF-8 immediately and admit edits after an exact room sync.</summary>
    public static HickoryEditor CreateReplica(uint clientId, byte[] savedUtf8) => new(new EditorBuffer(clientId, savedUtf8));

    /// <summary>An owned Yjs update from a local edit or history replay.</summary>
    public event Action<byte[]>? ReplicaUpdateProduced;
    public event Action<IReadOnlyList<ReplicaSourceEdit>>? ReplicaSourceEdited;

    public sealed record WorkspaceEdit(long BaseRevision, long Start, long End, string Text)
    {
        public IReadOnlyList<ReplicaSourceEdit>? Batch { get; init; }
        public long Caret { get; init; }
    }
    public event Action<WorkspaceEdit>? WorkspaceSourceEdited;
    public event Action<WorkspaceEdit, bool>? WorkspaceEditDelivered;
    public event Action? WorkspaceCaretChanged;
    public event Action? WorkspaceCaretInvalidated;
    public event Action? WorkspaceHoverRequested;
    public event Action? WorkspaceHoverPointerInvalidated;
    private Func<Keys, bool>? workspaceCaretKey;
    private Func<char, bool>? workspaceCaretText;
    private byte[]? sourcePairPath;
    private readonly List<NativeSourcePair> sourcePairs = [];

    public void SetWorkspaceSourcePairPath(string path)
    {
        sourcePairs.Clear();
        try { sourcePairPath = path.Length is > 0 and <= 4096 ? new System.Text.UTF8Encoding(false, true).GetBytes(path) : null; }
        catch (System.Text.EncoderFallbackException) { sourcePairPath = null; }
    }

    public void SetWorkspaceCaretKeyHandler(Func<Keys, bool> handler) => workspaceCaretKey = handler;
    public void SetWorkspaceCaretTextHandler(Func<char, bool> handler) => workspaceCaretText = handler;
    public long WorkspaceRevision { get; private set; }

    public byte[]? ReplicaStateVector() => IsDisposed ? null : buffer.StateVector();
    public byte[]? ReplicaUpdateSince(byte[] vector) => IsDisposed ? null : buffer.UpdateSince(vector);

    private HickoryEditor(EditorBuffer document)
    {
        buffer = document;
        snapshot = buffer.Capture();
        window = TextWindow.Load(snapshot, 0, Math.Min(snapshot.Lines - 1, Overscan * 2));
        input = new NativeText(this) { Dock = DockStyle.Fill };
        RefreshReadOnly();
        Controls.Add(input);
        Controls.Add(scroll);

        input.ScrollObserved += () => { ObserveScroll(); WorkspaceCaretChanged?.Invoke(); };
        input.TextChanged += (_, _) => Commit();
        input.SelectionChanged += (_, _) =>
        {
            if (!installing && sourceSelections is { } group && Selection() != group.Primary)
                ClearSourceSelections();
            RefreshMarkdownViews();
            WorkspaceCaretChanged?.Invoke();
        };
        input.ReadOnlyChanged += (_, _) => { if (input.ReadOnly) ClearSourceSelections(); };
        input.GotFocus += (_, _) => WorkspaceCaretChanged?.Invoke();
        input.LostFocus += (_, _) => WorkspaceCaretInvalidated?.Invoke();
        scroll.Scroll += (_, args) => { Install(args.NewValue, Selection()); WorkspaceCaretChanged?.Invoke(); };
        input.HandleCreated += (_, _) => { RefreshViewport(); ScheduleMarkdown(); };
        input.SizeChanged += (_, _) => { RefreshViewport(); findPanel?.Place(); };
        input.FontChanged += (_, _) => RefreshViewport();
        input.DpiChangedAfterParent += (_, _) => RefreshViewport();
        RefreshViewport();
    }

    public long SourceLineCount => snapshot.Lines;

    // The minimap needs at most one bounded length per sample, even when
    // RichEdit's document window or a single logical row is very large.
    public sealed record MinimapDensity(long Lines, int[] Lengths);

    public MinimapDensity? ReadMinimapDensity(int samples)
    {
        if (IsDisposed || samples is < 1 or > 512) return null;
        var lines = snapshot.Lines;
        var lengths = new int[(int)Math.Min(lines, samples)];
        for (var row = 0; row < lengths.Length; row++)
        {
            var line = row * lines / lengths.Length;
            if (snapshot.Line(line) is not { } span) return null;
            var end = span.End;
            if (line + 1 < lines && end > span.Start)
            {
                end--;
                if (end > span.Start && snapshot.Read(new SourceSpan(end - 1, end)) == "\r") end--;
            }
            lengths[row] = (int)Math.Min(end - span.Start, 64);
        }
        return new MinimapDensity(lines, lengths);
    }

    public bool ScrollWorkspaceMinimap(long line, bool end = false)
    {
        if (line < 0 || line >= snapshot.Lines || ReadWorkspaceView() is not { } view) return false;
        ScrollToSourceLine(line);
        if (end) input.ShowLine(input.NativeLineCount - 1);
        input.RestoreHorizontalPosition(view.Horizontal);
        return true;
    }

    public readonly record struct WorkspaceView(long Anchor, long Caret, int Top, long Origin,
        int Horizontal, int Column, bool BeforeWrap, long FirstVisible = 0, long LastVisible = 0);

    public WorkspaceView? ReadWorkspaceView()
    {
        if (IsDisposed || installing || input.Composing || pendingProjectionSelection is not null || !input.IsHandleCreated)
            return null;
        var selected = Selection();
        var top = scroll.Value;
        if (snapshot.Line(top) is not { } row) return null;
        var origin = VisibleOrigin() ?? row.Start;
        var bottom = input.GetCharIndexFromPosition(new Point(1, Math.Max(0, input.ClientSize.Height - 1)));
        var firstVisible = snapshot.LineAt(origin) ?? top;
        var lastVisible = snapshot.LineAt(window.Source(bottom)) ?? firstVisible;
        return new WorkspaceView(selected.Anchor, selected.Caret, top, origin,
            input.ReadScrollPosition().Width, 0, selected.BeforeWrap, firstVisible, Math.Max(firstVisible, lastVisible));
    }

    public bool RevealWorkspaceSelection(long revision, long anchor, long caret, WorkspaceView? viewport)
    {
        if (IsDisposed || installing || input.Composing || pendingProjectionSelection is not null ||
            revision != WorkspaceRevision || snapshot.LineAt(anchor) is null ||
            snapshot.LineAt(caret) is null || snapshot.SplitsCrlf(anchor) || snapshot.SplitsCrlf(caret)) return false;
        if (viewport is { } saved && (saved.Top < 0 || saved.Horizontal < 0 ||
            snapshot.LineAt(saved.Origin) != saved.Top || snapshot.SplitsCrlf(saved.Origin))) return false;
        var selection = WindowSelection.Directed(anchor, caret, viewport?.BeforeWrap == true);
        ClearWorkspaceCaretMarks();
        if (viewport is not { } view)
        {
            RevealHistorySelection(selection);
            return parked is null;
        }
        Install(Math.Min(view.Top, MaximumTop), selection, topOffset: view.Origin);
        input.RestoreHorizontalPosition(view.Horizontal);
        return true;
    }

    // Call hints can read the active end of a linked selection without
    // granting the edit authority of an ordinary collapsed caret.
    public (long Offset, Rectangle Bounds, bool Linked, long Anchor)? ReadWorkspaceCaret(bool includeLinked = false)
    {
        if (IsDisposed || installing || input.Composing || !input.Focused || !input.Visible ||
            parked is not null || pendingProjectionSelection is not null || sourceSelections is not null) return null;
        var selected = Selection();
        var linkedField = linked?.Contains(selected.Range) == true;
        if (linkedField ? !includeLinked : selected.Start != selected.End || input.SelectionLength != 0) return null;
        var local = input.GetPositionFromCharIndex(input.SelectionStart + (selected.Backward ? 0 : input.SelectionLength));
        var bounds = new Rectangle(local.X, local.Y, 1, input.Font.Height);
        return input.ClientRectangle.IntersectsWith(bounds)
            ? (selected.Caret, new Rectangle(PointToClient(input.PointToScreen(local)), bounds.Size), linkedField, selected.Anchor) : null;
    }

    public void FocusWorkspaceSource() => input.Focus();

    public readonly record struct WorkspaceHoverTarget(long Offset, long Anchor, Point Point, bool Pointer);

    public WorkspaceHoverTarget? ReadWorkspaceHover(bool pointer)
    {
        if (!pointer)
        {
            if (ReadWorkspaceCaret(includeLinked: true) is not { } caret) return null;
            var point = input.PointToClient(PointToScreen(new Point(caret.Bounds.Left, caret.Bounds.Bottom)));
            return new WorkspaceHoverTarget(caret.Offset, caret.Anchor, point, false);
        }
        if (Control.MouseButtons != MouseButtons.None) return null;
        return ReadWorkspacePointer(input.PointToClient(Control.MousePosition));
    }

    private WorkspaceHoverTarget? ReadWorkspacePointer(Point mouse)
    {
        if (IsDisposed || installing || input.Composing || !input.IsHandleCreated || !input.Visible ||
            pendingProjectionSelection is not null) return null;
        if (!input.ClientRectangle.Contains(mouse)) return null;
        var local = input.GetCharIndexFromPosition(mouse);
        if (local < 0 || local >= window.Text.Length || window.Text[local] is '\r' or '\n') return null;
        if (local > 0 && char.IsLowSurrogate(window.Text[local])) local--;
        var glyph = input.GetPositionFromCharIndex(local);
        var next = local + (char.IsHighSurrogate(window.Text[local]) ? 2 : 1);
        var edge = input.GetPositionFromCharIndex(next);
        var end = edge.Y == glyph.Y ? edge.X : glyph.X + input.Font.Height;
        if (mouse.Y < glyph.Y || mouse.Y >= glyph.Y + input.Font.Height || mouse.X < glyph.X || mouse.X >= end) return null;
        var offset = window.Source(local);
        return new WorkspaceHoverTarget(offset, offset, mouse, true);
    }

    public bool PresentWorkspaceHover(WorkspaceHoverTarget target, string documentation)
    {
        if (ReadWorkspaceHover(target.Pointer) != target || documentation.Length > 8192) return false;
        var problems = WorkspaceDiagnosticText(target.Offset);
        var label = problems.Length == 0 ? documentation : documentation.Length == 0 ? problems : problems + "\n\n" + documentation;
        if (label.Length == 0) input.HideDiagnosticTooltip();
        else input.ShowSourceTooltip(label, target.Point, target.Pointer);
        return label.Length != 0;
    }

    public void HideWorkspaceHover() => input.HideDiagnosticTooltip();

    private string WorkspaceDiagnosticText(long offset) => HasCurrentDiagnostics() ? string.Join("\n\n",
        diagnostics.TakeWhile(mark => mark.From <= offset).Where(mark => offset < mark.To || offset == mark.From)
            .Take(4).Select(mark => mark.Message)) : "";

    public readonly record struct Occurrence(long From, long To, int Kind);

    public bool SetWorkspaceOccurrences(long revision, long caret, Occurrence[] marks)
    {
        if (revision != WorkspaceRevision || ReadWorkspaceCaret()?.Offset != caret ||
            marks.Length > 4000 || marks.Any(mark => mark.To <= mark.From || mark.Kind is < 1 or > 3 ||
                snapshot.LineAt(mark.From) is null || snapshot.LineAt(mark.To) is null ||
                snapshot.SplitsCrlf(mark.From) || snapshot.SplitsCrlf(mark.To))) return false;
        if (occurrenceSource != snapshot || occurrenceCaret != caret) ClearWorkspaceCaretMarks();
        occurrences = marks.OrderBy(mark => mark.From).ToArray();
        occurrenceSource = snapshot;
        occurrenceCaret = caret;
        input.Invalidate();
        return true;
    }

    public bool SetWorkspaceDelimiters(long revision, long caret, Occurrence[] marks)
    {
        if (revision != WorkspaceRevision || ReadWorkspaceCaret()?.Offset != caret || marks.Length > 2 ||
            marks.Any(mark => mark.From < 0 || mark.To <= mark.From || mark.To - mark.From != 1 || mark.Kind is < 1 or > 2 ||
                snapshot.Read(new SourceSpan(mark.From, mark.To)) is not { } ch ||
                !"()[]{}".Contains(ch, StringComparison.Ordinal))) return false;
        if (occurrenceSource != snapshot || occurrenceCaret != caret) ClearWorkspaceCaretMarks();
        delimiters = marks;
        occurrenceSource = snapshot;
        occurrenceCaret = caret;
        input.Invalidate();
        return true;
    }

    public void ClearWorkspaceCaretMarks()
    {
        if (occurrenceSource is null) return;
        occurrences = [];
        delimiters = [];
        occurrenceSource = null;
        input.Invalidate();
    }

    public bool MoveToWorkspaceOccurrence(bool forward)
    {
        if (occurrenceSource != snapshot || ReadWorkspaceCaret()?.Offset != occurrenceCaret) return false;
        long? wrap = null, previous = null, next = null;
        foreach (var mark in occurrences)
        {
            if (mark.From <= occurrenceCaret && occurrenceCaret < mark.To) continue;
            if (forward && mark.From > occurrenceCaret)
            {
                next = mark.From;
                break;
            }
            if (wrap is null || !forward) wrap = mark.From;
            if (mark.From < occurrenceCaret) previous = mark.From;
        }
        if ((forward ? next ?? wrap : previous ?? wrap) is not long target) return false;
        ClearWorkspaceCaretMarks();
        RevealHistorySelection(new WindowSelection(target, target));
        return true;
    }

    public bool CompleteWorkspaceSource(long revision, long caret, IReadOnlyList<ReplicaSourceEdit> edits, long selected,
        WorkspaceLinkedField[]? fields = null)
    {
        if (revision != WorkspaceRevision || ReadWorkspaceCaret()?.Offset != caret || input.ReadOnly || buffer.IsReplica ||
            selected < 0 || edits.Count > EditorBuffer.Snapshot.MatchLimit) return false;
        var selection = new WindowSelection(selected, selected);
        LinkedState? next = null;
        if (fields is { Length: > 0 })
        {
            if (fields.Length > LinkedState.Limit || fields.Any(field => field.From < 0 || field.To < field.From ||
                    field.Index < 0 || field.Id < 0 || field.Parent < 0 || field.ScopeExit))
                return false;
            var first = fields.Where(field => field.Editable && field.Index > 0).OrderBy(field => field.Index).FirstOrDefault();
            if (first.Index == 0 || first.To != selected) return false;
            selection = new WindowSelection(first.From, first.To);
            next = new LinkedState((WorkspaceLinkedField[])fields.Clone(), first.Index);
        }
        var batch = ReplacementBatch.Prepare(snapshot, edits);
        if (batch is null || !batch.CanPlaceCaret(snapshot, selected)) return false;
        if (batch.Forward.Length > 0) return ApplyReplacementBatch(snapshot, batch, selection, next);
        if (next is not null && !snapshot.ValidateLinkedFields(next)) return false;
        linked = next;
        RevealHistorySelection(selection);
        return true;
    }

    public string ReadWorkspaceLinkedCompletion()
    {
        var current = ReadWorkspaceCaret(includeLinked: true);
        return current is { Linked: true } && linked is { } state
            ? System.Text.Encoding.UTF8.GetString(state.Metadata(current.Value.Anchor)) : "";
    }

    public bool ContinueWorkspaceCompletion(long revision, long anchor, long caret,
        IReadOnlyList<ReplicaSourceEdit> edits, long selected, WorkspaceLinkedField[] fields, WorkspaceLinkedCompletion metadata)
    {
        var current = ReadWorkspaceCaret(includeLinked: true);
        if (revision != WorkspaceRevision || current is not { Linked: true } || current.Value.Offset != caret ||
            current.Value.Anchor != anchor || input.ReadOnly || buffer.IsReplica || metadata.Anchor < 0 ||
            metadata.Anchor > selected || metadata.Active <= 0 || metadata.Scopes.ValueKind != JsonValueKind.Array ||
            edits.Count > EditorBuffer.Snapshot.MatchLimit || fields.Length is 0 or > LinkedState.Limit ||
            fields.Any(field => field.From < 0 || field.To < field.From || field.Index < 0 || field.Id <= 0 || field.Parent < 0))
            return false;
        var selection = new WindowSelection(metadata.Anchor, selected);
        var next = new LinkedState((WorkspaceLinkedField[])fields.Clone(), metadata.Active, metadata.Scopes);
        if (!EditorBuffer.Snapshot.ValidateScope(next, selection)) return false;
        var batch = ReplacementBatch.Prepare(snapshot, edits);
        if (batch is null || !batch.CanPlaceCaret(snapshot, metadata.Anchor) || !batch.CanPlaceCaret(snapshot, selected)) return false;
        if (batch.Forward.Length > 0) return ApplyReplacementBatch(snapshot, batch, selection, next);
        if (!snapshot.ValidateLinkedFields(next)) return false;
        linked = next;
        RevealHistorySelection(selection);
        return true;
    }

    /// <summary>Apply reviewed source with the preview holding focus and preserve native draft history.</summary>
    public bool ApplyReviewedWorkspaceSource(long revision, long anchor, long caret, IReadOnlyList<ReplicaSourceEdit> edits,
        (long Anchor, long Caret)? target = null)
    {
        if (revision != WorkspaceRevision || ReadWorkspaceView() is not { } view || view.Anchor != anchor ||
            view.Caret != caret || input.ReadOnly || buffer.IsReplica || edits.Count is 0 or > EditorBuffer.Snapshot.MatchLimit)
            return false;
        var batch = ReplacementBatch.Prepare(snapshot, edits);
        if (batch is null) return false;
        if (target is not { } after) return ApplyReplacementBatch(snapshot, batch);
        // A line move places the caret relative to the moved text, which
        // differs from mapping it through an arbitrary replacement batch.
        if (!batch.CanPlaceCaret(snapshot, after.Anchor) ||
            !batch.CanPlaceCaret(snapshot, after.Caret)) return false;
        if (batch.Forward.Length == 0) return RevealWorkspaceSelection(revision, after.Anchor, after.Caret, null);
        return ApplyReplacementBatch(snapshot, batch, WindowSelection.Directed(after.Anchor, after.Caret));
    }

    public sealed class PreparedWorkspaceDraft : IDisposable
    {
        private readonly IDisposable draft;
        private readonly Action publish;

        internal PreparedWorkspaceDraft(IDisposable draft, Action publish) =>
            (this.draft, this.publish) = (draft, publish);
        public void Publish() => publish();
        public void Dispose() => draft.Dispose();
    }

    // Only the host's group reply publishes the new drafts back to the workspace.
    // Each private rope is checked before any native editor adopts its result.
    public PreparedWorkspaceDraft? PrepareReviewedDraft(long revision, long anchor, long caret, IReadOnlyList<ReplicaSourceEdit> edits)
    {
        if (revision != WorkspaceRevision || ReadWorkspaceView() is not { } view || view.Anchor != anchor ||
            view.Caret != caret || input.ReadOnly || buffer.IsReplica || edits.Count is 0 or > EditorBuffer.Snapshot.MatchLimit)
            return null;
        var source = snapshot;
        if (ReplacementBatch.Prepare(source, edits) is not { Forward.Length: > 0 } batch ||
            buffer.PrepareDraft(source, batch.Forward) is not { } draft) return null;
        var before = Selection();
        var after = batch.MapSelection(before);
        after = after with {
            Start = draft.SplitsCrlf(after.Start) ? after.Start + 1 : after.Start,
            End = draft.SplitsCrlf(after.End) ? after.End + 1 : after.End,
        };
        return new PreparedWorkspaceDraft(draft, () => {
            buffer.PublishDraft(source, draft);
            AdoptSourceChange();
            history.Record(batch, before, after, linked, null);
            linked = null;
            WorkspaceRevision++;
            RevealHistorySelection(after);
        });
    }

    /// <summary>Send Save after queued text or cell edits have reached the workspace.</summary>
    public void QueueWorkspaceSave(Action save)
    {
        if (IsDisposed || input.Composing) return;
        var grid = markdownViews.Values.OfType<DataGridView>().FirstOrDefault(view => view.IsCurrentCellInEditMode);
        if (grid is null) BeginInvoke(save);
        // CellEndEdit queues the source mutation, which then queues the edit notification.
        else if (grid.EndEdit()) BeginInvoke(() => BeginInvoke(save));
    }

    /// <summary>Adopt the workspace's next draft only while its baseline is current.</summary>
    public bool SynchronizeWorkspaceSource(long expectedRevision, string text, long caret)
    {
        if (IsDisposed || installing || input.Composing || buffer.IsReplica ||
            expectedRevision != WorkspaceRevision || caret < 0 || caret > text.Length) return false;
        var index = (int)caret;
        if (index > 0 && index < text.Length &&
            (text[index - 1] == '\r' && text[index] == '\n' ||
             char.IsHighSurrogate(text[index - 1]) && char.IsLowSurrogate(text[index]))) return false;
        if (!buffer.Replace(snapshot, new SourceSpan(0, snapshot.Length), text)) return false;

        WorkspaceRevision++;
        workspaceEpoch++;
        generation++;
        history.Clear();
        sourcePairs.Clear();
        linked = null;
        ClearSourceSelections();
        pendingProjectionSelection = null;
        previousSelection = null;
        var current = buffer.Capture();
        snapshot.Dispose();
        snapshot = current;
        InvalidateMarkdown();
        UpdateScrollRange();
        Install((int)Math.Min(snapshot.LineAt(caret) ?? 0, MaximumTop), new SourceSpan(caret, caret), reveal: true);
        return true;
    }

    [System.ComponentModel.DefaultValue(false)]
    public bool ReadOnly
    {
        get => input.ReadOnly;
        set { hostReadOnly = value; RefreshReadOnly(); }
    }
    private bool hostReadOnly, roomAdmitted, roomWriteEnabled;
    private Uri? roomAddress;
    private CancellationTokenSource? roomLifetime;
    private RoomPresence? roomPresence;

    private void RefreshReadOnly()
    {
        input.ReadOnly = hostReadOnly || buffer.HasSavedPreview || (roomAddress is not null && !roomWriteEnabled);
        findPanel?.RefreshAuthority();
    }

    /// <summary>Reflow the visible source window while retaining its source selection.</summary>
    public bool SetSoftWrap(SoftWrap policy)
    {
        if (installing || input.Composing || !Enum.IsDefined(policy)) return false;
        if (wrapping != policy)
        {
            wrapping = policy;
            if (policy != SoftWrap.Code)
            {
                codeWrapRevision = null;
                codeWrapIndex?.Dispose();
                codeWrapIndex = null;
            }
            RefreshViewport();
        }
        return true;
    }

    public (long Start, long Length) SourceSelection
    {
        get
        {
            var span = Selection();
            return (span.Start, span.End - span.Start);
        }
    }

    public void SelectAllSource()
    {
        if (installing || input.Composing) return;
        ClearSourceSelections();
        FlushPendingProjection();
        var top = input.IsHandleCreated ? input.TopLine : 0;
        installing = true;
        try
        {
            previousSelection = null;
            ProjectSelection(new SourceSpan(0, snapshot.Length));
            if (input.IsHandleCreated) input.ShowLine(top);
        }
        finally { installing = false; }
        RefreshMarkdownViews();
    }

    public string? ReadSourceLine(long line) =>
        snapshot.Line(line) is { } span ? snapshot.Read(span) : null;

    /// <summary>Reveal a UTF-16 source boundary, including an offset on an oversized line.</summary>
    public bool RevealSourceOffset(long offset)
    {
        if (input.Composing || snapshot.LineAt(offset) is not long line ||
            (offset > 0 && offset < snapshot.Length && snapshot.Read(new SourceSpan(offset - 1, offset + 1)) == "\r\n"))
            return false;
        var selected = new SourceSpan(offset, offset);
        if (!input.IsHandleCreated) input.CreateControl();
        Install((int)Math.Min(line, MaximumTop), selected, reveal: true);
        return parked is null;
    }

    public void ScrollToSourceLine(long line, bool moveCaret = false)
    {
        var position = Math.Clamp(line, 0, snapshot.Lines - 1);
        var selection = moveCaret && snapshot.Line(position) is { } span
            ? new SourceSpan(span.Start, span.Start) : Selection();
        if (!input.IsHandleCreated) input.CreateControl();
        Install(checked((int)Math.Min(position, MaximumTop)), selection, reveal: moveCaret);
    }

    public void OpenFind()
    {
        if (IsDisposed || input.Composing) return;
        if (findPanel is null)
        {
            findPanel = new FindPanel(this);
            Controls.Add(findPanel);
        }
        findPanel.Open();
    }

    protected override bool ProcessCmdKey(ref Message message, Keys keyData)
    {
        if (!input.Composing && !installing)
        {
            if (keyData == (Keys.Control | Keys.F)) { OpenFind(); return true; }
            if (keyData is Keys.F3 or (Keys.Shift | Keys.F3))
            {
                if (findPanel?.Visible != true) OpenFind();
                findPanel?.Find(keyData != Keys.F3);
                return true;
            }
        }
        return base.ProcessCmdKey(ref message, keyData);
    }

    private sealed class FindPanel : TableLayoutPanel
    {
        private readonly HickoryEditor owner;
        private readonly TextBox query = new() { Name = "source-find-query", AccessibleName = "Find", PlaceholderText = "Find", MaxLength = 1024, Width = 164 };
        private readonly TextBox replacement = new() { Name = "source-find-replacement", AccessibleName = "Replace with", PlaceholderText = "Replace with", Width = 164 };
        private readonly CheckBox matchCase = new() { Text = "Match case", AutoSize = true };
        private readonly Label status = new() { Name = "source-find-status", AutoSize = true };
        private readonly Button replace = new() { Text = "Replace", AutoSize = true };
        private readonly Button replaceAll = new() { Text = "Replace all", AutoSize = true };
        private readonly Button selectMatches = new() { Text = "Select all matches", Name = "source-find-select-matches", AutoSize = true };
        private CancellationTokenSource? pending;
        private EditorBuffer.Snapshot? expected;
        private SourceSpan? match;

        internal FindPanel(HickoryEditor owner)
        {
            this.owner = owner;
            Name = "source-find-panel";
            AutoSize = true;
            AutoSizeMode = AutoSizeMode.GrowAndShrink;
            ColumnCount = 4;
            RowCount = 3;
            Padding = new Padding(4);
            BackColor = SystemColors.Control;
            BorderStyle = BorderStyle.FixedSingle;
            var previous = new Button { Text = "Previous", AutoSize = true };
            var next = new Button { Text = "Next", AutoSize = true };
            var close = new Button { Text = "×", AccessibleName = "Close Find", AutoSize = true };
            Controls.Add(query, 0, 0);
            Controls.Add(previous, 1, 0);
            Controls.Add(next, 2, 0);
            Controls.Add(close, 3, 0);
            Controls.Add(replacement, 0, 1);
            Controls.Add(matchCase, 1, 1);
            Controls.Add(replace, 2, 1);
            Controls.Add(replaceAll, 3, 1);
            Controls.Add(selectMatches, 0, 2);
            Controls.Add(status, 1, 2);
            SetColumnSpan(status, 3);
            query.TextChanged += (_, _) => Retire();
            replacement.TextChanged += (_, _) => { if (pending is not null) Retire(); };
            matchCase.CheckedChanged += (_, _) => Retire();
            previous.Click += (_, _) => Find(true);
            next.Click += (_, _) => Find(false);
            replace.Click += (_, _) => ReplaceCurrent();
            replaceAll.Click += (_, _) => FindAll(select: false);
            selectMatches.Click += (_, _) => FindAll(select: true);
            close.Click += (_, _) => Dismiss();
            VisibleChanged += (_, _) => { if (!Visible) Retire(); };
            owner.input.SelectionChanged += (_, _) => RefreshAuthority();
            owner.input.TextChanged += (_, _) => RefreshAuthority();
            RefreshAuthority();
        }

        internal void Open()
        {
            Show();
            Place();
            BringToFront();
            query.Focus();
            query.SelectAll();
        }

        internal void Place()
        {
            Location = new Point(Math.Max(owner.input.Left, owner.input.Right - PreferredSize.Width - 6), owner.input.Top + 6);
        }

        protected override bool ProcessCmdKey(ref Message message, Keys keyData)
        {
            if (keyData == Keys.Escape) { Dismiss(); return true; }
            if (query.Focused && (keyData is Keys.Enter or (Keys.Shift | Keys.Enter)))
            {
                Find(keyData != Keys.Enter);
                return true;
            }
            return base.ProcessCmdKey(ref message, keyData);
        }

        internal async void Find(bool backward)
        {
            Retire();
            if (query.Text.Length == 0 || owner.input.Composing) return;
            using var cancellation = new CancellationTokenSource();
            pending = cancellation;
            using var source = owner.buffer.Capture();
            var revision = owner.snapshot;
            var selected = owner.Selection();
            var literal = query.Text;
            var caseSensitive = matchCase.Checked;
            status.Text = "Finding…";
            try
            {
                var found = await Task.Run(() => source.FindLiteral(literal, selected.Range, backward, caseSensitive, cancellation.Token));
                if (IsDisposed || Disposing || !Visible || pending != cancellation) return;
                if (owner.snapshot != revision || owner.Selection() != selected || owner.input.Composing)
                {
                    status.Text = "Source or selection changed. Find again.";
                    return;
                }
                if (found is not { } span || owner.snapshot.LineAt(span.End) is not long line)
                {
                    status.Text = "No matches.";
                    return;
                }
                owner.ClearSourceSelections();
                owner.Install((int)Math.Min(line, owner.MaximumTop), span, reveal: true);
                expected = revision;
                match = span;
                status.Text = "";
                RefreshAuthority();
            }
            catch (OperationCanceledException) when (cancellation.IsCancellationRequested) { }
            finally { if (pending == cancellation) { pending = null; RefreshAuthority(); } }
        }

        private bool Writable() => !owner.IsDisposed && !owner.installing && !owner.input.ReadOnly && !owner.input.Composing;

        private bool CanReplace() => Writable() &&
            expected == owner.snapshot && match is { } span && owner.Selection().Range == span;

        internal void RefreshAuthority()
        {
            replace.Enabled = CanReplace();
            replaceAll.Enabled = pending is null && query.Text.Length != 0 && Writable();
            selectMatches.Enabled = replaceAll.Enabled && !owner.buffer.IsReplica;
        }

        private void ReplaceCurrent()
        {
            if (CanReplace() && match is { } span && expected is { } revision && revision.Read(span) is { } original)
            {
                if (original != replacement.Text) owner.ReplaceSelection(revision, span, replacement.Text, original);
                var accepted = owner.snapshot != revision || original == replacement.Text;
                Retire();
                status.Text = accepted ? "Replaced match." : "Source or selection changed. Find again.";
            }
        }

        private async void FindAll(bool select)
        {
            Retire();
            if (!Writable() || query.Text.Length == 0) return;
            using var cancellation = new CancellationTokenSource();
            pending = cancellation;
            using var source = owner.buffer.Capture();
            var revision = owner.snapshot;
            var literal = query.Text;
            var text = replacement.Text;
            var selected = owner.Selection();
            var caseSensitive = matchCase.Checked;
            status.Text = "Finding matches…";
            RefreshAuthority();
            try
            {
                var result = await Task.Run(() =>
                {
                    var ranges = select
                        ? source.FindAllLiterals(literal, caseSensitive, cancellation.Token, SourceSelectionGroup.Limit)
                        : source.FindAllLiterals(literal, caseSensitive, cancellation.Token);
                    return (Ranges: ranges, Batch: select || ranges is null ? null :
                        ReplacementBatch.Prepare(source, ranges, text, cancellation.Token));
                });
                if (IsDisposed || Disposing || !Visible || pending != cancellation) return;
                if (owner.snapshot != revision || !Writable())
                    status.Text = "Source changed or is unavailable. Find again.";
                else if (result.Ranges is not { } ranges)
                    status.Text = "Too many matches. Narrow your search.";
                else if (ranges.Length == 0)
                    status.Text = "No matches.";
                else if (select)
                {
                    if (owner.Selection() == selected && owner.SelectSourceMatches(ranges, selected.End)) Dismiss();
                    else status.Text = "Source or selection changed. Find again.";
                }
                else if (result.Batch is { } batch && owner.ApplyReplacementBatch(revision, batch))
                    status.Text = $"Replaced {ranges.Length} matches.";
                else
                    status.Text = "The replacement could not be applied.";
            }
            catch (OperationCanceledException) when (cancellation.IsCancellationRequested) { }
            finally { if (pending == cancellation) { pending = null; RefreshAuthority(); } }
        }

        internal void Retire()
        {
            var previous = pending;
            pending = null;
            previous?.Cancel();
            expected = null;
            match = null;
            status.Text = "";
            RefreshAuthority();
        }

        private void Dismiss()
        {
            Hide();
            owner.input.Focus();
        }
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            installing = true;
            findPanel?.Retire();
            roomLifetime?.Cancel();
            markdownTimer?.Dispose();
            ClearMarkdownViews();
            codeWrapIndex?.Dispose();
            codeWrapIndex = null;
            snapshot.Dispose();
            buffer.Dispose();
        }
        base.Dispose(disposing);
    }

    /// <summary>Join a room from a mounted control on the WinForms UI thread.</summary>
    public async Task RunReplicaRoomAsync(Uri address, Action<ReplicaRoomState>? stateChanged = null,
        CancellationToken cancellationToken = default, Func<CancellationToken, Task<bool>>? authorize = null)
    {
        RoomConnection.CheckAddress(address);
        if (!buffer.IsReplica || IsDisposed || !IsHandleCreated || InvokeRequired ||
            SynchronizationContext.Current is not WindowsFormsSynchronizationContext)
            throw new InvalidOperationException("Mount a replica on the WinForms UI thread before joining a room.");
        if (roomLifetime is not null ||
            (roomAddress is null ? snapshot.Length != 0 && !buffer.HasSavedPreview : roomAddress != address))
            throw new InvalidOperationException("Join one room per replica, starting empty or with a saved preview.");

        using var lifetime = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
        roomLifetime = lifetime;
        roomAddress = address;
        roomWriteEnabled = false;
        RefreshReadOnly();
        roomPresence ??= new RoomPresence(buffer.ClientId, LocalRoomCaret, SetPeerCarets);
        var room = new RoomConnection(address, ReplicaStateVector, ReplicaUpdateSince, ApplyReplicaUpdate,
            handler => ReplicaUpdateProduced += handler, handler => ReplicaUpdateProduced -= handler, roomPresence);
        var adopted = false;
        bool Admit()
        {
            if (!buffer.HasSavedPreview) return true;
            if (!buffer.AdmitSavedPreview()) return false;
            var retained = snapshot;
            snapshot = buffer.Capture();
            retained.Dispose();
            adopted = true;
            return true;
        }
        try
        {
            await room.RunAsync(roomAdmitted, state =>
            {
                if (IsDisposed || Disposing) return;
                if (state == ReplicaRoomState.Synced)
                {
                    roomAdmitted = true;
                    roomWriteEnabled = true;
                }
                else if (state is ReplicaRoomState.Closed or ReplicaRoomState.Failed or ReplicaRoomState.PreviewConflict)
                    roomWriteEnabled = false;
                RefreshReadOnly();
                if (adopted)
                {
                    adopted = false;
                    ClearMarkdownViews();
                    RefreshMarkdownViews();
                }
                if (state == ReplicaRoomState.Synced) input.Invalidate();
                stateChanged?.Invoke(state);
            }, lifetime.Token, Admit, authorize);
        }
        finally
        {
            roomLifetime = null;
            roomWriteEnabled = false;
            if (!IsDisposed && !Disposing) RefreshReadOnly();
        }
    }

    private IReadOnlyDictionary<uint, byte[]> peerCarets = new Dictionary<uint, byte[]>();

    private byte[]? LocalRoomCaret()
    {
        if (!input.Focused || input.Composing || installing || buffer.HasSavedPreview) return null;
        var selected = Selection();
        return selected.Start == selected.End ? buffer.Anchor(snapshot, selected.End, right: true) : null;
    }

    private void SetPeerCarets(IReadOnlyDictionary<uint, byte[]> positions)
    {
        peerCarets = positions;
        if (!IsDisposed && !Disposing) input.Invalidate();
    }

    /// <summary>Return a resolved source position, including offscreen peers.</summary>
    public long? PeerCaretOffset(uint actor) => IsDisposed || buffer.HasSavedPreview ||
        !peerCarets.TryGetValue(actor, out var anchor) ? null : buffer.Resolve(anchor);

    private void PaintPeerCarets(Graphics graphics)
    {
        if (installing || input.Composing || pendingProjectionSelection.HasValue) return;
        foreach (var actor in peerCarets.Keys)
        {
            if (PeerCaretOffset(actor) is not long offset || window.Local(offset) is not int local) continue;
            var point = input.GetPositionFromCharIndex(local);
            var caret = new Rectangle(point.X, point.Y, Math.Max(2, input.DeviceDpi / 48), input.Font.Height);
            if (!input.ClientRectangle.IntersectsWith(caret)) continue;
            var color = SystemInformation.HighContrast ? SystemColors.Highlight : (actor % 4) switch
            {
                0 => Color.RoyalBlue, 1 => Color.MediumVioletRed, 2 => Color.SeaGreen, _ => Color.DarkOrange
            };
            using var brush = new SolidBrush(color);
            graphics.FillRectangle(brush, Rectangle.Intersect(input.ClientRectangle, caret));
        }
    }

    // Reproject each row through the current native window. An installation,
    // edit or IME composition can retire the snapshot before the web relay runs.
    private void PaintInlayHints(Graphics graphics)
    {
        if (inlaySnapshot != snapshot || installing || input.Composing || pendingProjectionSelection.HasValue) return;
        var content = Rectangle.Intersect(input.ClientRectangle, input.ReadFormattingRectangle());
        var fg = input.ForeColor;
        var bg = input.BackColor;
        var color = SystemInformation.HighContrast ? fg :
            Color.FromArgb((fg.R * 7 + bg.R * 3) / 10, (fg.G * 7 + bg.G * 3) / 10, (fg.B * 7 + bg.B * 3) / 10);
        foreach (var hint in inlayHints)
        {
            if (window.Local(hint.End, beforeWrap: true) is not int local || window.Source(local) != hint.End) continue;
            var point = input.GetPositionFromCharIndex(local);
            var left = point.X + Math.Max(4, input.DeviceDpi / 12);
            if (!content.Contains(point) || content.Right - left < input.DeviceDpi / 6) continue;
            var bounds = new Rectangle(left, point.Y, content.Right - left, input.Font.Height);
            TextRenderer.DrawText(graphics, hint.Label, input.Font, bounds, color,
                TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
        }
    }

    private void PaintWorkspaceCaretMarks(Graphics graphics)
    {
        if (occurrenceSource != snapshot || installing || input.Composing || pendingProjectionSelection.HasValue) return;
        var selected = Selection();
        if (selected.Start != occurrenceCaret || selected.End != occurrenceCaret) return;
        var visible = input.VisibleCharacterRange(window.Text.Length);
        using var text = new SolidBrush(Color.FromArgb(28, SystemColors.Highlight));
        using var read = new SolidBrush(Color.FromArgb(48, SystemColors.Highlight));
        using var write = new SolidBrush(Color.FromArgb(66, SystemInformation.HighContrast ? SystemColors.Highlight : Color.Peru));
        using var paired = new Pen(input.ForeColor);
        using var unmatched = new Pen(SystemInformation.HighContrast ? input.ForeColor : Color.IndianRed);
        foreach (var mark in occurrences)
        {
            if (mark.From >= window.End) break;
            Paint(mark, delimiter: false);
        }
        foreach (var mark in delimiters) Paint(mark, delimiter: true);

        void Paint(Occurrence mark, bool delimiter)
        {
            foreach (var clipped in VisibleMarkRectangles(mark.From, mark.To, visible))
                if (delimiter) graphics.DrawLine(mark.Kind == 2 ? unmatched : paired,
                    clipped.Left, clipped.Bottom - 1, clipped.Right - 1, clipped.Bottom - 1);
                else graphics.FillRectangle(mark.Kind == 3 ? write : mark.Kind == 2 ? read : text, clipped);
        }
    }

    private void PaintSourceSelections(Graphics graphics)
    {
        if (sourceSelections is not { } group || installing || input.Composing || pendingProjectionSelection.HasValue) return;
        var visible = input.VisibleCharacterRange(window.Text.Length);
        using var tint = new SolidBrush(Color.FromArgb(86, SystemColors.Highlight));
        using var caret = new Pen(input.ForeColor);
        for (var index = 0; index < group.Ranges.Length; index++)
        {
            if (index == group.PrimaryIndex) continue;
            var range = group.Ranges[index];
            if (range.Start != range.End)
            {
                foreach (var rect in VisibleMarkRectangles(range.Start, range.End, visible)) graphics.FillRectangle(tint, rect);
            }
            else if (window.Local(range.End) is int position && position >= visible.Start && position <= visible.End)
            {
                var point = input.GetPositionFromCharIndex(position);
                if (input.ClientRectangle.Contains(point))
                    graphics.DrawLine(caret, point.X, point.Y, point.X, point.Y + input.Font.Height - 1);
            }
        }
    }

    private bool HasCurrentDiagnostics() =>
        diagnosticSnapshot == snapshot && !installing && !input.Composing && !pendingProjectionSelection.HasValue;

    private void PaintFileReferences(Graphics graphics)
    {
        if (fileReferenceSnapshot != snapshot || installing || input.Composing || pendingProjectionSelection.HasValue) return;
        var visible = input.VisibleCharacterRange(window.Text.Length);
        using var pen = new Pen(SystemInformation.HighContrast ? input.ForeColor : SystemColors.HotTrack);
        foreach (var span in fileReferences)
        {
            if (span.Start >= window.End) break;
            foreach (var rect in VisibleMarkRectangles(span.Start, span.End, visible))
                graphics.DrawLine(pen, rect.Left, rect.Bottom - 1, rect.Right - 1, rect.Bottom - 1);
        }
    }

    private void PaintDiagnostics(Graphics graphics)
    {
        if (!HasCurrentDiagnostics()) return;
        var visible = input.VisibleCharacterRange(window.Text.Length);
        var start = window.Source(visible.Start);
        var end = window.Source(visible.End);
        using var error = DiagnosticPen(Color.IndianRed);
        using var warning = DiagnosticPen(Color.DarkGoldenrod);
        using var information = DiagnosticPen(input.ForeColor);
        foreach (var mark in diagnostics)
        {
            if (mark.From >= end) break;
            if (mark.To <= start) continue;
            var pen = mark.Severity == 1 ? error : mark.Severity == 2 ? warning : information;
            foreach (var rect in VisibleMarkRectangles(mark.From, mark.To, visible))
                graphics.DrawLine(pen, rect.Left, rect.Bottom - 2, rect.Right - 1, rect.Bottom - 2);
        }

        Pen DiagnosticPen(Color color) => new(SystemInformation.HighContrast ? input.ForeColor : color)
        {
            DashStyle = System.Drawing.Drawing2D.DashStyle.Dot
        };
    }

    // RichEdit supplies hit coordinates for the current projection, including
    // the visual row breaks inserted by the Rust-backed wrap window.
    private IEnumerable<Rectangle> VisibleMarkRectangles(long from, long to, LocalSpan visible)
    {
        if (from == to || to <= window.Start || from >= window.End) yield break;
        var range = window.Project(new WindowSelection(from, to));
        var end = Math.Min(range.End, visible.End);
        for (var start = Math.Max(range.Start, visible.Start); start < end;)
        {
            var newline = window.Text.IndexOf('\n', start, end - start);
            var stop = newline < 0 ? end : newline;
            if (stop > start)
            {
                var left = input.GetPositionFromCharIndex(start);
                var right = input.GetPositionFromCharIndex(stop);
                var rect = new Rectangle(Math.Min(left.X, right.X), left.Y, Math.Abs(right.X - left.X), input.Font.Height);
                var clipped = Rectangle.Intersect(input.ClientRectangle, rect);
                if (clipped.Width > 0 && clipped.Height > 0) yield return clipped;
            }
            start = stop + 1;
        }
    }

    private bool markdownEnabled, markdownUnavailable, markdownOpeningUnavailable;
    private bool markdownOpeningRequested, markdownExactRequested, markdownOpeningPending, markdownExactPending;
    private bool markdownOpening;
    private int markdownConfiguration;
    private Func<string, Control?>? equationRenderer, inlineEquationRenderer;
    private System.Windows.Forms.Timer? markdownTimer;
    private MarkdownPreviewIndex markdown = MarkdownPreviewIndex.Empty;
    private readonly Dictionary<(long Line, long? InlineStart), Control> markdownViews = [];

    /// <summary>Show standalone Markdown grids and optional equation views.</summary>
    public void ConfigureMarkdownPreviews(bool enabled, Func<string, Control?>? renderEquation = null,
                                          Func<string, Control?>? renderInlineEquation = null)
    {
        markdownEnabled = enabled;
        equationRenderer = renderEquation;
        inlineEquationRenderer = renderInlineEquation;
        markdownConfiguration++;
        InvalidateMarkdown();
    }

    private void ClearMarkdownViews()
    {
        var retired = markdownViews.Values.ToArray();
        markdownViews.Clear();
        foreach (var view in retired) view.Dispose();
    }

    private void InvalidateMarkdown()
    {
        markdown = MarkdownPreviewIndex.Empty;
        ClearMarkdownViews();
        ScheduleMarkdown();
    }

    private void ScheduleMarkdown()
    {
        if (!markdownEnabled || markdownUnavailable || !input.IsHandleCreated || IsDisposed || Disposing) return;
        markdownOpeningRequested = !markdownOpeningUnavailable;
        markdownExactRequested = true;
        if (markdownTimer is null)
        {
            markdownTimer = new System.Windows.Forms.Timer { Interval = 100 };
            markdownTimer.Tick += ScanMarkdown;
        }
        markdownTimer.Stop();
        markdownTimer.Start();
    }

    private void ScanMarkdown(object? sender, EventArgs args)
    {
        markdownTimer!.Stop();
        StartRequestedMarkdownReading();
    }

    private void StartRequestedMarkdownReading()
    {
        if (!markdownEnabled || markdownUnavailable || IsDisposed || Disposing || !input.IsHandleCreated || markdownOpeningPending) return;
        if (markdownOpeningRequested && !markdownOpeningUnavailable)
        {
            markdownOpeningRequested = false;
            ReadMarkdown(opening: true);
        }
        else if (markdownExactRequested && !markdownExactPending)
        {
            markdownExactRequested = false;
            ReadMarkdown(opening: false);
        }
    }

    private async void ReadMarkdown(bool opening)
    {
        var expected = snapshot;
        var configuration = markdownConfiguration;
        var includeEquations = equationRenderer is not null;
        var includeInline = inlineEquationRenderer is not null;
        using var captured = buffer.Capture();
        if (opening) markdownOpeningPending = true;
        else markdownExactPending = true;

        bool Current() => !IsDisposed && !Disposing && markdownEnabled && input.IsHandleCreated &&
            snapshot == expected && configuration == markdownConfiguration;
        try
        {
            var typography = proseFont is not null;
            var (reading, literals) = await Task.Run(() => (new MarkdownPreviewIndex(opening
                ? captured.ReadMarkdownOpening(includeEquations, includeInline)
                : captured.ReadMarkdownBlocks(includeInline)),
                !opening && typography ? captured.ReadMarkdownLiterals() : null));
            if (!Current() || (opening && reading.IsEmpty)) return;
            if (literals is not null)
            {
                typographySnapshot = snapshot;
                literalRanges = literals;
                PaintSourceColors();
            }
            markdown = reading;
            markdownOpening = opening;
            ClearMarkdownViews();
            if (Current()) RefreshMarkdownViews();
        }

        catch (EntryPointNotFoundException)
        {
            if (opening) markdownOpeningUnavailable = true;
            else markdownUnavailable = true;
        }
        catch (JsonException) { }
        finally
        {
            if (opening) markdownOpeningPending = false;
            else markdownExactPending = false;
            if (markdownTimer?.Enabled != true) StartRequestedMarkdownReading();
        }
    }

    private void RefreshMarkdownViews()
    {
        if (installing || !input.IsHandleCreated || IsDisposed || markdown.IsEmpty) return;
        var reading = markdown;
        var expected = snapshot;
        var active = new HashSet<(long Line, long? InlineStart)>();
        var visibleStart = TopSourceLine();
        var selection = Selection();
        var candidates = reading.BlocksIn(visibleStart, visibleStart + VisibleRows);
        if (reading.HasInline)
        {
            var visible = input.VisibleCharacterRange(window.Text.Length);
            var offsets = new SourceSpan(window.Source(visible.Start), window.Source(visible.End));
            candidates = candidates.Concat(reading.InlineIn(offsets));
        }
        foreach (var block in candidates)
        {
            if (MarkdownBounds(block, selection.Range) is not { } bounds) continue;
            var inline = block.InlineSpan;
            var key = (block.First, inline?.Start);
            if (!markdownViews.TryGetValue(key, out var view))
            {
                view = MakeMarkdownView(block, inline?.Start ?? snapshot.Line(block.First)!.Value.Start, markdownOpening);
                if (IsDisposed || Disposing || snapshot != expected || !ReferenceEquals(markdown, reading))
                {
                    view?.Dispose();
                    return;
                }
                if (view is null) continue;
                markdownViews.Add(key, view);
                input.Controls.Add(view);
                view.BringToFront();
            }
            active.Add(key);
            view.Bounds = bounds;
        }
        foreach (var line in markdownViews.Keys.Where(line => !active.Contains(line)).ToArray())
        {
            markdownViews.Remove(line, out var view);
            view?.Dispose();
        }
    }

    private Rectangle? MarkdownBounds(MarkdownBlock block, SourceSpan selection)
    {
        if (block.Inline is not null)
        {
            if (block.InlineSpan is not { } span || (selection.Start < span.End && selection.End >= span.Start) ||
                window.Local(span.Start) is not int start || window.Local(span.End) is not int end || end <= start ||
                window.Source(start) != span.Start || window.Source(end) != span.End ||
                window.IntersectsWrap(new LocalSpan(start, end))) return null;

            var origin = input.GetPositionFromCharIndex(start);
            var edge = input.GetPositionFromCharIndex(end);
            var x = origin.X;
            foreach (var offset in StringInfo.ParseCombiningCharacters(window.Text[start..end]))
            {
                var point = input.GetPositionFromCharIndex(start + offset);
                if (point.Y != origin.Y || point.X < x || point.X > edge.X) return null;
                x = point.X;
            }
            var bounds = Rectangle.FromLTRB(origin.X, origin.Y, edge.X, origin.Y + input.Font.Height);
            return origin.Y == edge.Y && bounds.Width > 0 && input.ClientRectangle.Contains(bounds) ? bounds : null;
        }

        if (block.End > window.Last + 1 || block.End <= block.First ||
            snapshot.Line(block.First) is not { } first || snapshot.Line(block.End - 1) is not { } last ||
            (selection.Start < last.End && selection.End >= first.Start) || window.Local(first.Start) is not int lineStart ||
            window.Local(last.Start) is not int lineEnd || window.Local(last.End) is null) return null;
        var top = input.GetPositionFromCharIndex(lineStart).Y;
        var bottom = input.GetPositionFromCharIndex(lineEnd).Y + input.Font.Height;
        return top >= 0 && bottom <= input.ClientSize.Height && bottom > top
            ? new Rectangle(0, top, input.ClientSize.Width, bottom - top) : null;
    }

    private Control? MakeMarkdownView(MarkdownBlock block, long start, bool opening)
    {
        var expected = snapshot;
        Control? view;
        if (block.Rows is { Length: > 0 } rows)
        {
            if (rows[0].Length is 0 or > 128) return null;
            var grid = new DataGridView
            {
                AllowUserToAddRows = false, AllowUserToDeleteRows = false,
                AllowUserToResizeRows = false, RowHeadersVisible = true,
                RowHeadersWidthSizeMode = DataGridViewRowHeadersWidthSizeMode.DisableResizing,
                RowHeadersWidth = TextRenderer.MeasureText(rows.Length.ToString(), input.Font).Width + 12,
                RowHeadersBorderStyle = DataGridViewHeaderBorderStyle.None,
                EnableHeadersVisualStyles = false,
                RowHeadersDefaultCellStyle = new DataGridViewCellStyle
                {
                    Alignment = DataGridViewContentAlignment.MiddleRight,
                    BackColor = SystemColors.Control,
                    ForeColor = SystemColors.ControlText,
                    Font = input.Font,
                    Padding = new Padding(0, 0, 4, 0),
                },
                AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill,
                BackgroundColor = input.BackColor, BorderStyle = BorderStyle.None,
                ColumnHeadersHeightSizeMode = DataGridViewColumnHeadersHeightSizeMode.DisableResizing,
                ColumnHeadersHeight = Math.Max(4, input.Font.Height),
            };
            grid.RowTemplate.Height = Math.Max(4, input.Font.Height);
            foreach (var cell in rows[0]) grid.Columns.Add(new DataGridViewTextBoxColumn
                { HeaderText = cell.Text, SortMode = DataGridViewColumnSortMode.NotSortable });
            foreach (var row in rows.Skip(1))
            {
                var index = grid.Rows.Add(row.Take(grid.Columns.Count).Select(cell => (object)cell.Text).ToArray());
                grid.Rows[index].HeaderCell.Value = (index + 2).ToString();
                for (var column = 0; column < grid.Columns.Count; column++)
                    grid.Rows[index].Cells[column].ReadOnly = column >= row.Length || row[column].Span is null;
            }
            grid.CellBeginEdit += (_, args) => { if (input.ReadOnly) args.Cancel = true; };
            grid.CellValidating += (_, args) =>
            {
                if (args.RowIndex < 0 || args.ColumnIndex < 0) return;
                var cell = grid.Rows[args.RowIndex].Cells[args.ColumnIndex];
                var text = args.FormattedValue as string ?? "";
                if (text != (cell.Value as string) && !EditorBuffer.IsLiteralMarkdownCell(text))
                {
                    args.Cancel = true;
                    cell.ErrorText = "Enter a plain value or choose Show source to edit Markdown.";
                }
                else cell.ErrorText = "";
            };
            grid.CellEndEdit += (_, args) =>
            {
                if (grid.Disposing || grid.IsDisposed || args.RowIndex < 0 || args.ColumnIndex < 0) return;
                var native = grid.Rows[args.RowIndex].Cells[args.ColumnIndex];
                native.ErrorText = "";
                var row = rows[args.RowIndex + 1];
                if (args.ColumnIndex >= row.Length) return;
                var cell = row[args.ColumnIndex];
                var replacement = native.Value as string ?? "";
                if (cell.Span is null || replacement == cell.Text) return;
                BeginInvoke(() =>
                {
                    if (!ApplyTableCellEdit(expected, cell, replacement) && !native.ReadOnly && !grid.IsDisposed)
                        native.Value = cell.Text;
                });
            };
            view = grid;
            view.AccessibleName = "Markdown table";
        }
        else
        {
            var renderer = block.InlineSpan is not null ? inlineEquationRenderer : equationRenderer;
            view = block.Equation is { } equation ? renderer?.Invoke(equation) : null;
            if (view is null) return null;
            view.AccessibleName ??= block.InlineSpan is null ? "Display equation" : "Inline equation";
            if (block.InlineSpan is not null) view.Enabled = false;
        }
        var menu = new ContextMenuStrip();
        menu.Items.Add("Show source", null, (_, _) => BeginInvoke(() =>
        {
            if (IsDisposed || snapshot != expected) return;
            RevealSourceOffset(start);
            input.Focus();
        }));
        view.ContextMenuStrip ??= menu;
        view.Disposed += (_, _) => menu.Dispose();
        var prefix = opening ? "markdown-opening" : "markdown";
        view.Name = block.InlineSpan is { } span ? $"{prefix}-inline-{span.Start}" : $"{prefix}-{block.First}";
        view.Dock = DockStyle.None;
        return view;
    }

    private bool ApplyTableCellEdit(EditorBuffer.Snapshot expected, MarkdownCell cell, string replacement)
    {
        if (IsDisposed || installing || input.ReadOnly || input.Composing ||
            snapshot != expected || cell.Span is not { } span) return false;
        var before = Selection();
        if (!buffer.ReplaceMarkdownCell(expected, cell, replacement, out var update)) return false;
        ClearSourceSelections();
        linked = null;

        long Shift(long offset) => offset <= span.Start ? offset
            : offset >= span.End ? offset + replacement.Length - (span.End - span.Start)
            : span.Start + replacement.Length;
        var after = before with { Start = Shift(before.Start), End = Shift(before.End) };
        if (!buffer.IsReplica) history.Record(span.Start, cell.Text, replacement, before, after);
        snapshot = buffer.Capture();
        expected.Dispose();
        InvalidateMarkdown();
        previousSelection = null;
        UpdateScrollRange();
        Install(scroll.Value, after);
        input.Focus();
        PublishWorkspaceEdit(span, replacement);
        PublishReplicaUpdate(update);
        return true;
    }

    private int VisibleRows => Math.Max(1, input.ClientSize.Height / Math.Max(1, input.Font.Height));
    private int MaximumTop => Math.Max(0, scroll.Maximum - scroll.LargeChange + 1);

    private void RefreshViewport()
    {
        if (installing) return;
        if (input.Composing) { deferredViewport = true; return; }
        deferredViewport = false;
        var selected = Selection();
        var topOffset = VisibleOrigin();
        UpdateScrollRange();
        Install(Math.Min(scroll.Value, MaximumTop), selected, topOffset: topOffset);
    }

    private void UpdateScrollRange()
    {
        var wasInstalling = installing;
        installing = true;
        try
        {
            scroll.Maximum = (int)Math.Min(int.MaxValue, snapshot.Lines - 1);
            scroll.LargeChange = wrapping == SoftWrap.Off ? VisibleRows : 1;
            scroll.Visible = snapshot.Lines > (wrapping == SoftWrap.Off ? VisibleRows : 1);
            scroll.Value = Math.Min(scroll.Value, MaximumTop);
        }
        finally { installing = wasInstalling; }
    }

    private WindowSelection Selection() => input.CompositionSelection ?? pendingProjectionSelection ?? parked ??
        (window.Selection(new LocalSpan(input.SelectionStart, input.SelectionStart + input.SelectionLength))
            with { Backward = input.IsBackwardSelection });

    private void ProjectSelection(WindowSelection selected)
    {
        var projected = window.Project(selected);
        parked = window.Local(selected.Start).HasValue && window.Local(selected.End).HasValue ? null : selected;
        input.SelectDirected(projected.Start, projected.End - projected.Start, selected.Backward);
    }

    private long? VisibleOrigin()
    {
        if (!input.IsHandleCreated || !window.HasWraps) return null;
        var local = input.GetFirstCharIndexFromLine(input.TopLine);
        return local >= 0 && local <= window.Text.Length ? window.Source(local) : null;
    }

    private long TopSourceLine() => VisibleOrigin() is long origin && snapshot.LineAt(origin) is long line
        ? line : window.First + input.TopLine;

    private CodeWrapHandle? CurrentCodeWrap()
    {
        if (wrapping != SoftWrap.Code || !input.IsHandleCreated) return null;
        if (codeWrapRevision == snapshot) return codeWrapIndex;
        codeWrapIndex?.Dispose();
        codeWrapIndex = null;
        codeWrapRevision = null;
        if (snapshot.Lines <= 1) return null;
        if (snapshot.Length <= 262_144)
        {
            codeWrapRevision = snapshot;
            return codeWrapIndex = snapshot.IndexCode();
        }
        if (!codeWrapPending && SynchronizationContext.Current is WindowsFormsSynchronizationContext)
            _ = IndexLargeCode(snapshot, buffer.Capture());
        return null;
    }

    private async Task IndexLargeCode(EditorBuffer.Snapshot revision, EditorBuffer.Snapshot source)
    {
        codeWrapPending = true;
        var index = await Task.Run(() =>
        {
            using (source) return source.IndexCode();
        });
        codeWrapPending = false;
        if (IsDisposed || Disposing || wrapping != SoftWrap.Code || snapshot != revision)
        {
            index?.Dispose();
            if (!IsDisposed && !Disposing) CurrentCodeWrap();
            return;
        }
        codeWrapRevision = revision;
        codeWrapIndex = index;
        if (index is not null) RefreshViewport();
    }

    private void Install(int top, WindowSelection selected, bool reveal = false, long? topOffset = null)
    {
        if (input.Composing) { deferredViewport = true; return; }
        if (sourceSelections is { } group && group.Primary.Range != selected.Range) ClearSourceSelections();
        generation++;
        installing = true;
        try
        {
            var keepSlice = top == scroll.Value && snapshot.Line(window.First) is { } prior &&
                window.Start > prior.Start;
            var first = keepSlice ? window.First : Math.Max(0, top - Overscan);
            var last = Math.Max(first, Math.Min(snapshot.Lines - 1, (long)top + VisibleRows + Overscan));
            var startHint = keepSlice ? window.Start : (long?)null;
            var next = TextWindow.Load(snapshot, first, last, startHint);
            if (reveal && next.Local(selected.Caret) is null && snapshot.LineAt(selected.Caret) is long line)
            {
                next = TextWindow.AtOffset(snapshot, line, selected.Caret);
                top = (int)Math.Min(int.MaxValue, line);
            }
            pendingProjectionSelection = null;
            window = wrapping == SoftWrap.Off ? next : input.WrapWindow(next, wrapping, CurrentCodeWrap());
            if (input.Text != window.Text) input.Text = window.Text;
            PaintSourceColors();
            ProjectSelection(selected);
            scroll.Value = Math.Min(top, MaximumTop);
            if (input.IsHandleCreated)
            {
                var local = topOffset is long origin ? window.Local(origin)
                    : snapshot.Line(top) is { } visibleRow ? window.Local(visibleRow.Start) : null;
                input.ShowLine(window.HasWraps && local is int offset
                    ? input.GetLineFromCharIndex(offset) : (int)Math.Max(0, top - window.First));
                if (reveal && parked is null) input.ScrollToCaret();
            }
        }
        finally { installing = false; }
        RefreshMarkdownViews();
    }

    private void ObserveScroll()
    {
        if (installing || !input.IsHandleCreated || input.Composing) return;
        var top = (int)Math.Min(TopSourceLine(), MaximumTop);
        scroll.Value = top;
        RefreshMarkdownViews();
        if ((window.First > 0 && top < window.First + 4) ||
            (window.Last < snapshot.Lines - 1 && (long)top + VisibleRows > window.Last - 4))
        {
            var revision = generation;
            var origin = VisibleOrigin();
            BeginInvoke(() =>
            {
                if (!IsDisposed && generation == revision)
                    Install(scroll.Value, Selection(), topOffset: origin);
            });
        }
    }

    private bool BeforeInput(bool pointer, int direction)
    {
        if (installing) return true;
        FlushPendingProjection();
        if (pointer)
        {
            parked = null;
            previousSelection = null;
            return true;
        }
        if (parked is { } saved && saved.End - saved.Start <= TextWindow.Limit &&
            snapshot.LineAt(saved.Caret) is long line)
            Install((int)Math.Min(line, MaximumTop), saved, reveal: true);
        if (parked is not null) return false;
        previousSelection = new LocalSpan(input.SelectionStart, input.SelectionStart + input.SelectionLength);
        previousSelectionBackward = input.IsBackwardSelection;
        editDirection = direction;
        return true;
    }

    private void FlushPendingProjection()
    {
        if (pendingProjectionSelection is { } saved && !input.Composing)
            Install(scroll.Value, saved, reveal: true);
    }

    private void FinishComposition()
    {
        Commit(restoreSelectionOnFailure: true);
        if (deferredViewport) RefreshViewport();
        if (deferredSourceColors) PaintSourceColors();
    }

    private void Commit(bool restoreSelectionOnFailure = false)
    {
        if (installing || input.Composing || pendingProjectionSelection.HasValue) return;
        var before = previousSelection;
        var originalSelection = before is { } selected
            ? window.Selection(selected) with { Backward = previousSelectionBackward }
            : (WindowSelection?)null;
        previousSelection = null;
        if (parked is { } saved)
        {
            Install(scroll.Value, saved);
            return;
        }

        var after = input.Text;
        if (window.Text == after) return;
        ClearSourceSelections();
        var removed = window.Text.Length - after.Length;
        if (before is { } caret && caret.Start == caret.End && removed > 0)
        {
            if (editDirection < 0) before = new LocalSpan(Math.Max(0, caret.Start - removed), caret.End);
            if (editDirection > 0) before = new LocalSpan(caret.Start, caret.End + removed);
        }

        var edit = TextEdit.Find(window.Text, after, before);
        var source = new SourceSpan(window.Source(edit.Before.Start), window.Source(edit.Before.End));
        var replacement = window.SourceReplacement(edit.Text);
        var ambiguousWrap = window.HasWraps && (
            source.Start == source.End && replacement.Length == 0 ||
            window.IntersectsWrap(edit.Before) && edit.Text.Contains('\n') && edit.Before != before);
        if (!ambiguousWrap && linked?.Contains(source) == true)
        {
            var prior = originalSelection ?? source;
            if (!EditLinked(source, replacement, prior, deferProjection: true)) QueueLinkedProjection(prior);
            return;
        }
        var original = input.ReadOnly || ambiguousWrap ? null : snapshot.Read(source);
        byte[]? update = null;
        var committed = original is not null && buffer.Replace(snapshot, source, replacement, out update);
        if (committed)
        {
            linked = null;
            var current = buffer.Capture();
            snapshot.Dispose();
            snapshot = current;
            InvalidateMarkdown();
            var rows = replacement.Count(c => c == '\n') - original!.Count(c => c == '\n');
            var last = Math.Clamp(window.Last + rows, window.First, snapshot.Lines - 1);
            var next = TextWindow.Load(snapshot, window.First, last, window.Start);
            window = wrapping == SoftWrap.Off ? next : input.WrapWindow(next, wrapping, CurrentCodeWrap());
            UpdateScrollRange();
            var fallback = source.Start + replacement.Length;
            var finalSelection = window.Text == after ? Selection() : new SourceSpan(fallback, fallback);
            if (!buffer.IsReplica)
                history.Record(source.Start, original!, replacement, originalSelection ?? source, finalSelection);
            if (window.Text == after)
            {
                PaintSourceColors();
                PublishWorkspaceEdit(source, replacement, input.NativeTyping);
                PublishReplicaUpdate(update);
                return;
            }
        }

        var restart = source.Start + (committed ? replacement.Length : 0);
        var restore = !committed && (restoreSelectionOnFailure || wrapping != SoftWrap.Off) &&
            originalSelection is { } selectedBefore
            ? selectedBefore : new SourceSpan(restart, restart);
        if (wrapping != SoftWrap.Off || restoreSelectionOnFailure) pendingProjectionSelection = restore;
        var revision = ++generation;
        BeginInvoke(() =>
        {
            if (!IsDisposed && generation == revision)
                Install(scroll.Value, restore, reveal: true);
        });
        if (committed) PublishWorkspaceEdit(source, replacement, input.NativeTyping);
        PublishReplicaUpdate(update);
    }

    private void PublishWorkspaceEdit(SourceSpan source, string replacement, bool keyboard = false)
    {
        if (buffer.IsReplica)
        {
            if (ReplicaSourceEdited is not null) PublishReplicaEdits([new(source.Start, source.End, replacement)]);
            return;
        }
        PublishWorkspaceEdit(new WorkspaceEdit(WorkspaceRevision++, source.Start, source.End, replacement), keyboard);
    }

    private void PublishWorkspaceEdit(WorkspaceEdit edit, bool keyboard = false)
    {
        if (sourcePairs.Count > 0)
        {
            if (edit.Batch is { } batch)
                for (var index = batch.Count - 1; index >= 0; index--)
                    MapSourcePairs(batch[index].Start, batch[index].End, batch[index].Text.Length);
            else
                MapSourcePairs(edit.Start, edit.End, edit.Text.Length);
        }
        if (WorkspaceSourceEdited is null && WorkspaceEditDelivered is null) return;
        var epoch = workspaceEpoch;
        BeginInvoke(() =>
        {
            if (IsDisposed || epoch != workspaceEpoch) return;
            WorkspaceSourceEdited?.Invoke(edit);
            WorkspaceEditDelivered?.Invoke(edit, keyboard);
        });
    }

    private void MapSourcePairs(long from, long to, int inserted)
    {
        var start = (nuint)from;
        var end = (nuint)to;
        for (var index = sourcePairs.Count - 1; index >= 0; index--)
        {
            var entry = sourcePairs[index];
            if (entry.Open >= start && entry.Open < end || entry.Close >= start && entry.Close < end)
            {
                sourcePairs.RemoveAt(index);
                continue;
            }
            if (entry.Open >= end) entry.Open = entry.Open - end + start + (nuint)inserted;
            if (entry.Close >= end) entry.Close = entry.Close - end + start + (nuint)inserted;
            sourcePairs[index] = entry;
        }
    }

    private void PublishReplicaEdits(IReadOnlyList<ReplicaSourceEdit>? edits)
    {
        if (edits is not { Count: > 0 }) return;
        BeginInvoke(() => { if (!IsDisposed) ReplicaSourceEdited?.Invoke(edits); });
    }

    private void PublishReplicaUpdate(byte[]? update)
    {
        if (update is not { Length: > 0 }) return;
        if (peerCarets.Count > 0) input.Invalidate();
        ReplicaUpdateProduced?.Invoke(update);
    }

    /// <summary>Apply a peer update without publishing it as a local edit.</summary>
    public ReplicaMergeResult ApplyReplicaUpdate(byte[] update)
    {
        if (IsDisposed || !buffer.IsReplica) return ReplicaMergeResult.Refused;
        if (installing || input.Composing || pendingProjectionSelection.HasValue) return ReplicaMergeResult.Busy;
        if (buffer.HasSavedPreview)
            return buffer.Merge(update) < 0 ? ReplicaMergeResult.Refused : ReplicaMergeResult.Unchanged;
        List<ReplicaSourceEdit>? edits = ReplicaSourceEdited is null ? null : [];
        var result = ApplyReplicaChange(() => buffer.Merge(update, edits));
        if (result == ReplicaMergeResult.Applied) PublishReplicaEdits(edits);
        return result;
    }

    private ReplicaMergeResult ApplyReplicaChange(Func<int> change)
    {
        var selected = Selection();
        var top = input.IsHandleCreated ? TopSourceLine() : scroll.Value;
        var origin = VisibleOrigin() ?? snapshot.Line(top)?.Start;
        var start = buffer.Anchor(snapshot, selected.Start, right: true);
        var end = selected.Start == selected.End ? start : buffer.Anchor(snapshot, selected.End, right: false);
        var viewport = origin is long offset ? buffer.Anchor(snapshot, offset, right: true) : null;

        var result = change();
        if (result < 0) return ReplicaMergeResult.Refused;
        if (result == 0) return ReplicaMergeResult.Unchanged;

        var current = buffer.Capture();
        snapshot.Dispose();
        snapshot = current;
        InvalidateMarkdown();
        previousSelection = null;
        UpdateScrollRange();

        long Translate(byte[]? anchor, long fallback, bool right)
        {
            var boundary = Math.Clamp(buffer.Resolve(anchor) ?? fallback, 0, snapshot.Length);
            if (snapshot.LineAt(boundary) is null ||
                (boundary > 0 && boundary < snapshot.Length && snapshot.Read(new SourceSpan(boundary - 1, boundary + 1)) == "\r\n"))
                boundary += right ? 1 : -1;
            return boundary;
        }
        var startOffset = Translate(start, selected.Start, right: true);
        var endOffset = selected.Start == selected.End ? startOffset : Translate(end, selected.End, right: false);
        var newOrigin = origin is long oldOrigin ? Translate(viewport, oldOrigin, right: true) : (long?)null;
        var newTop = newOrigin is long first ? snapshot.LineAt(first) ?? top : top;
        Install((int)Math.Clamp(newTop, 0, MaximumTop),
            selected with { Start = Math.Min(startOffset, endOffset), End = Math.Max(startOffset, endOffset) },
            topOffset: newOrigin);
        if (peerCarets.Count > 0) input.Invalidate();
        return ReplicaMergeResult.Applied;
    }

    private bool CanReplayHistory(bool undo) => !IsDisposed && !installing && !input.ReadOnly && !input.Composing &&
        (buffer.IsReplica ? buffer.CanReplay(undo) : history.Available(undo));

    private bool ApplyReplacementBatch(EditorBuffer.Snapshot captured, ReplacementBatch batch,
        WindowSelection? completionSelection = null, LinkedState? linkedAfter = null,
        WindowSelection? priorSelection = null, bool deferProjection = false, char? typed = null,
        SourceSelectionGroup? groupAfter = null)
    {
        if (IsDisposed || installing || input.ReadOnly || input.Composing || snapshot != captured) return false;
        if (batch.Forward.Length == 0) return true;
        FlushPendingProjection();
        var before = priorSelection ?? Selection();
        var linkedBefore = linked;
        var groupBefore = groupAfter is null ? null : sourceSelections;
        if (!buffer.ReplaceMany(captured, batch.Forward, out var update, linkedAfter)) return false;
        AdoptSourceChange();
        linked = linkedAfter;
        var after = completionSelection ?? batch.MapSelection(before);
        after = after with {
            Start = snapshot.SplitsCrlf(after.Start) ? after.Start + 1 : after.Start,
            End = snapshot.SplitsCrlf(after.End) ? after.End + 1 : after.End,
        };
        groupAfter = groupAfter?.Normalize(snapshot);
        sourceSelections = groupAfter?.Ranges.Length > 1 ? groupAfter : null;
        if (!buffer.IsReplica) history.Record(batch, before, after, linkedBefore, linkedAfter, groupBefore, sourceSelections);
        if (deferProjection) QueueLinkedProjection(after);
        else RevealHistorySelection(after);
        if (buffer.IsReplica)
        {
            // Room mirrors consume each range in the result of the preceding edit.
            if (ReplicaSourceEdited is not null) PublishReplicaEdits(batch.Forward.Reverse().ToArray());
            PublishReplicaUpdate(update);
        }
        else
        {
            PublishWorkspaceEdit(new WorkspaceEdit(WorkspaceRevision++, 0, 0, typed?.ToString() ?? "")
                { Batch = Array.AsReadOnly(batch.Forward), Caret = after.Caret }, keyboard: typed is not null);
        }
        return true;
    }

    private void QueueLinkedProjection(WindowSelection selection)
    {
        pendingProjectionSelection = selection;
        var projection = ++generation;
        BeginInvoke(() =>
        {
            if (!IsDisposed && projection == generation) FlushPendingProjection();
        });
    }

    private bool EditLinked(SourceSpan range, string text, WindowSelection before, bool deferProjection)
    {
        if (linked is not { } current || input.ReadOnly || snapshot.PlanLinkedEdit(current, range, text) is not { } plan ||
            ReplacementBatch.Prepare(snapshot, plan.Edits) is not { } batch) return false;
        if (batch.Forward.Length > 0)
            return ApplyReplacementBatch(snapshot, batch, plan.Selection, plan.Next, before, deferProjection);
        if (deferProjection) QueueLinkedProjection(plan.Selection);
        else RevealHistorySelection(plan.Selection);
        return true;
    }

    private bool PairWorkspaceInput(char key)
    {
        if (sourcePairPath is not { } path || installing || input.ReadOnly || input.Composing ||
            !input.Focused || buffer.IsReplica || linked is not null ||
            key is not ('(' or ')' or '[' or ']' or '{' or '}' or '\'' or '"' or '\0')) return false;
        FlushPendingProjection();
        var selected = Selection();
        if (selected.Start < 0 || selected.End < 0) return false;
        var index = sourcePairs.FindLastIndex(pair => pair.Close == (nuint)selected.End);
        NativeSourcePair? tracked = index >= 0 ? sourcePairs[index] : null;
        if (key == '\0' && tracked is null) return false;
        var baseSource = snapshot;
        if (baseSource.PlanSourcePair(path, selected, key, tracked) is not { } plan) return false;

        var after = new WindowSelection((long)plan.Selection.Start, (long)plan.Selection.End);
        if (plan.Kind == NativeSourcePairPlan.Skip)
        {
            sourcePairs.RemoveAt(index);
            RevealHistorySelection(after);
            WorkspaceCaretChanged?.Invoke();
            return true;
        }

        var span = new SourceSpan((long)plan.Edit.Start, (long)plan.Edit.End);
        var insert = plan.Kind == NativeSourcePairPlan.Insert;
        var text = "";
        if (insert)
        {
            if (baseSource.Read(span) is not { } selection) return false;
            text = key + selection + (char)plan.Closing;
        }
        var batch = ReplacementBatch.Prepare(baseSource, [new(span.Start, span.End, text)]);
        if (batch is null || !ApplyReplacementBatch(baseSource, batch, after,
            priorSelection: selected, typed: after.Start == after.End && insert ? key : null)) return false;
        if (insert)
        {
            if (sourcePairs.Count == 256) sourcePairs.RemoveAt(0);
            sourcePairs.Add(new NativeSourcePair
            {
                Open = plan.Edit.Start, Close = plan.Edit.End + 1, Opening = key, Closing = plan.Closing,
            });
        }
        return true;
    }

    private bool HandleWorkspaceLanguageKey(Keys keys)
    {
        if (keys is Keys.Tab or Keys.Escape)
            return workspaceCaretKey?.Invoke(keys) == true || HandleLinkedKey(keys);
        if (keys == (Keys.Control | Keys.Shift | Keys.Enter) &&
            ReadWorkspaceCaret() is { } caret && FollowFileReference(caret.Offset)) return true;
        return HandleLinkedKey(keys) || workspaceCaretKey?.Invoke(keys) == true;
    }

    private bool HandleLinkedKey(Keys keys)
    {
        if (linked is not { } current || input.ReadOnly || input.Composing) return false;
        if (keys == Keys.Escape)
        {
            linked = null;
            WorkspaceCaretInvalidated?.Invoke();
            return true;
        }
        if (keys != Keys.Tab && keys != (Keys.Shift | Keys.Tab)) return false;
        FlushPendingProjection();
        var selection = Selection();
        if (!current.Contains(selection.Range)) return false;
        var backward = keys != Keys.Tab;
        if (current.Scopes is { ValueKind: JsonValueKind.Array } scopes && scopes.GetArrayLength() > 0)
        {
            if (snapshot.StepLinkedScope(current, selection, backward) is not { } step) return false;
            linked = step.State;
            RevealHistorySelection(step.Selection);
            WorkspaceCaretChanged?.Invoke();
            return true;
        }
        var fields = current.Fields.Where(field => field.Editable && field.Index > 0);
        var next = backward ? fields.Where(field => field.Index < current.Active).OrderByDescending(field => field.Index).FirstOrDefault()
            : fields.Where(field => field.Index > current.Active).OrderBy(field => field.Index).FirstOrDefault();
        if (next.Index == 0)
        {
            if (backward) return false;
            next = current.Fields.First(field => field.Index == 0);
        }
        linked = next.Index == 0 ? null : current with { Active = next.Index };
        RevealHistorySelection(new WindowSelection(next.From, next.To));
        WorkspaceCaretChanged?.Invoke();
        return true;
    }

    private bool ReplayHistory(bool undo)
    {
        if (!CanReplayHistory(undo)) return false;
        if (buffer.IsReplica)
        {
            FlushPendingProjection();
            byte[]? update = null;
            List<ReplicaSourceEdit>? edits = ReplicaSourceEdited is null ? null : [];
            var result = ApplyReplicaChange(() =>
            {
                update = buffer.Replay(undo, edits);
                return update is null ? -1 : update.Length == 0 ? 0 : 1;
            });
            if (result != ReplicaMergeResult.Applied) return false;
            PublishReplicaEdits(edits);
            PublishReplicaUpdate(update);
            return true;
        }
        if (!history.Replay(buffer, snapshot, undo, out var selected, out var edit, out var restored, out var restoredGroup)) return false;
        AdoptSourceChange();
        linked = restored;
        sourceSelections = restoredGroup;
        RevealHistorySelection(selected);
        if (edit.Batch is { } batch)
            PublishWorkspaceEdit(new WorkspaceEdit(WorkspaceRevision++, 0, 0, "")
                { Batch = Array.AsReadOnly(batch), Caret = selected.Caret });
        else
            PublishWorkspaceEdit(edit.Range, edit.Text);
        return true;
    }

    private void AdoptSourceChange()
    {
        linked = null;
        ClearSourceSelections();
        var current = buffer.Capture();
        snapshot.Dispose();
        snapshot = current;
        InvalidateMarkdown();
        previousSelection = null;
        UpdateScrollRange();
    }

    private void RevealHistorySelection(WindowSelection selected)
    {
        var line = snapshot.LineAt(selected.Caret) ?? 0;
        var top = scroll.Value;
        if (line < top || line >= (long)top + VisibleRows) top = (int)Math.Min(line, MaximumTop);
        Install(top, selected, reveal: true);
    }

    private bool SelectionGroupAvailable() => !IsDisposed && !installing && !buffer.IsReplica &&
        !input.ReadOnly && !input.Composing;

    public bool SelectSourceRectangle()
    {
        if (!SelectionGroupAvailable() || SourceSelectionGroup.Rectangle(snapshot, Selection()) is not { } group)
            return false;
        ShowSourceSelections(group);
        return true;
    }

    public bool AddSourceCursor(int direction)
    {
        if (!SelectionGroupAvailable()) return false;
        var current = sourceSelections ?? new SourceSelectionGroup([Selection()], 0);
        if (current.AddAdjacent(snapshot, direction) is not { } group) return false;
        ShowSourceSelections(group);
        return true;
    }

    private bool SelectSourceMatches(SourceSpan[] ranges, long origin)
    {
        if (!SelectionGroupAvailable() || SourceSelectionGroup.FromMatches(snapshot, ranges, origin) is not { } group)
            return false;
        ShowSourceSelections(group);
        return true;
    }

    private void ShowSourceSelections(SourceSelectionGroup group)
    {
        sourceSelections = group.Ranges.Length > 1 ? group : null;
        linked = null;
        ClearWorkspaceCaretMarks();
        RevealHistorySelection(group.Primary);
        input.Invalidate();
        WorkspaceCaretInvalidated?.Invoke();
    }

    private void ClearSourceSelections()
    {
        if (sourceSelections is null) return;
        sourceSelections = null;
        input.Invalidate();
    }

    private bool EditSourceSelections(string text, int direction = 0)
    {
        if (sourceSelections is not { } before || installing || input.ReadOnly || input.Composing ||
            Selection() != before.Primary || before.Prepare(snapshot, text, direction) is not { } plan) return false;
        return ApplyReplacementBatch(snapshot, plan.Batch, plan.Group.Primary, groupAfter: plan.Group);
    }

    private bool HandleSelectionGroupKey(Keys keys)
    {
        if (sourceSelections is null) return false;
        if (keys == Keys.Escape) ClearSourceSelections();
        else if (keys is Keys.Back or Keys.Delete) EditSourceSelections("", keys == Keys.Back ? -1 : 1);
        else return false;
        return true;
    }

    private enum SelectionCommand { Copy, Cut, Paste, Delete }

    private bool HandleSelectionCommand(SelectionCommand command)
    {
        if (installing || input.Composing) return false;
        FlushPendingProjection();
        var selected = Selection();
        if (sourceSelections is not null && command is SelectionCommand.Paste or SelectionCommand.Delete)
        {
            try
            {
                var text = command == SelectionCommand.Paste ? Clipboard.GetText(TextDataFormat.UnicodeText) : "";
                if (command == SelectionCommand.Delete || text.Length > 0)
                    EditSourceSelections(text, command == SelectionCommand.Delete ? 1 : 0);
            }
            catch (ExternalException) { }
            return true;
        }
        var nativeWindow = parked is null && !window.HasWraps ? window : null;
        if ((nativeWindow is not null && command != SelectionCommand.Paste) ||
            (selected.Start == selected.End && command != SelectionCommand.Paste)) return false;
        if (input.ReadOnly && command != SelectionCommand.Copy) return true;
        var captured = snapshot;
        var nativeSelectedUnits = input.SelectionLength;
        string? original = null;
        var replacement = "";
        try
        {
            switch (command)
            {
                case SelectionCommand.Copy:
                case SelectionCommand.Cut:
                    original = captured.Read(selected.Range);
                    if (original is null) return true;
                    // CF_UNICODETEXT ends at NUL. A cut must not discard
                    // source that the destination clipboard cannot hold.
                    if (command == SelectionCommand.Cut && original.Contains('\0')) return true;
                    Clipboard.SetText(original, TextDataFormat.UnicodeText);
                    if (command == SelectionCommand.Copy) return true;
                    break;
                case SelectionCommand.Paste:
                    replacement = Clipboard.GetText(TextDataFormat.UnicodeText);
                    if (replacement.Length == 0) return nativeWindow is null;
                    if (nativeWindow is not null)
                    {
                        if (IsDisposed || snapshot != captured || Selection() != selected) return true;
                        var oversized = nativeWindow.OversizedNativePaste(replacement, nativeSelectedUnits);
                        if (oversized is null) return false;
                        replacement = oversized;
                    }
                    break;
            }
        }
        catch (ExternalException) { return nativeWindow is null; }

        return ReplaceSelection(captured, selected.Range, replacement, original, before: selected);
    }

    private bool ReplaceSelection(EditorBuffer.Snapshot captured, SourceSpan selected,
                                  string replacement, string? original = null, WindowSelection? before = null)
    {
        var previous = before ?? selected;
        if (IsDisposed || installing || input.ReadOnly || Selection() != previous || snapshot != captured) return true;
        if (linked?.Contains(selected) == true)
        {
            EditLinked(selected, replacement, previous, deferProjection: false);
            return true;
        }
        original ??= captured.Read(selected);
        if (original is null || !buffer.Replace(captured, selected, replacement, out var update)) return true;
        ClearSourceSelections();
        linked = null;
        var current = buffer.Capture();
        snapshot.Dispose();
        snapshot = current;
        InvalidateMarkdown();
        previousSelection = null;
        var caret = selected.Start + replacement.Length;
        var after = new SourceSpan(caret, caret);
        if (!buffer.IsReplica) history.Record(selected.Start, original, replacement, previous, after);
        UpdateScrollRange();
        Install((int)Math.Min(snapshot.LineAt(caret) ?? 0, MaximumTop), after, reveal: true);
        PublishWorkspaceEdit(selected, replacement);
        PublishReplicaUpdate(update);
        return true;
    }

    private bool HandleWrapBoundary(Keys key)
    {
        if (installing || input.Composing || parked is not null || input.SelectionLength != 0 ||
            window.WrapBoundary(input.SelectionStart) is not { } seam) return false;
        var local = input.SelectionStart;
        if (key is Keys.Left or Keys.Right)
        {
            var edge = key == Keys.Left ? seam.Start : seam.End;
            if (local == edge) return false;
            input.Select(edge, 0);
            return true;
        }
        var backward = key == Keys.Back;
        if (input.ReadOnly || (!backward && key != Keys.Delete) ||
            (backward ? local <= seam.Start : local >= seam.End)) return false;
        var at = window.Source(local);
        if (snapshot.LineAt(at) is not long authored || snapshot.Line(authored) is not { } row ||
            snapshot.Read(row) is not { } text) return false;
        var stops = StringInfo.ParseCombiningCharacters(text);
        var index = Array.BinarySearch(stops, (int)(at - row.Start));
        if (index < 0) return false;
        var neighbor = backward ? index - 1 : index + 1;
        if (neighbor < 0 || neighbor > stops.Length) return false;
        var edgeOffset = row.Start + (neighbor == stops.Length ? text.Length : stops[neighbor]);
        return ReplaceSelection(snapshot, new SourceSpan(Math.Min(at, edgeOffset), Math.Max(at, edgeOffset)),
            "", before: Selection());
    }

    private bool MoveAcrossWindow(Keys key)
    {
        LineMotion? motion = key switch
        {
            Keys.Home => LineMotion.Start,
            Keys.End => LineMotion.End,
            Keys.Left => LineMotion.Left,
            Keys.Right => LineMotion.Right,
            _ => null,
        };
        if (motion is null) return false;
        var selection = Selection();
        if (parked is not null && selection.Start < selection.End)
        {
            if (key == Keys.Left) return RevealSourceOffset(selection.Start);
            if (key == Keys.Right) return RevealSourceOffset(selection.End);
        }
        return selection.Start == selection.End &&
            window.BoundaryTarget(snapshot, selection.End, motion.Value) is long target &&
            RevealSourceOffset(target);
    }

    private sealed class NativeText : RichTextBox
    {
        private const int GetFirstVisibleLine = 0x00ce;
        private const int GetLineCount = 0x00ba;
        private const int ScrollLines = 0x00b6;
        private const int GetFormattingRectangle = 0x00b2;
        private const int GetOleInterface = 0x043c; // EM_GETOLEINTERFACE
        private const int StartActive = 1; // tomSelStartActive
        private static readonly Guid TextDocumentInterface = new("8cc497c0-a1df-11ce-8098-00aa0047be5d");

        // TOM interfaces inherit IDispatch. These slots are the published
        // ITextDocument and ITextSelection vtables in the Windows SDK.
        private const int GetTextSelectionSlot = 8;
        private const int GetSelectionFlagsSlot = 58;
        private const int SetSelectionFlagsSlot = 59;
        [UnmanagedFunctionPointer(CallingConvention.StdCall)]
        private delegate int GetSelection(nint document, out nint selection);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)]
        private delegate int GetSelectionFlags(nint selection, out int flags);
        [UnmanagedFunctionPointer(CallingConvention.StdCall)]
        private delegate int SetSelectionFlags(nint selection, int flags);

        private readonly HickoryEditor owner;
        private (EditorBuffer.Snapshot Snapshot, WindowSelection Selection, char High)? pendingCharacter;
        private (int Width, int Dpi, Font Font, SoftWrap Mode)? wrapGeometry;
        private CodeWrapHandle? wrapContext;
        private readonly Dictionary<(string Line, long? Origin), int[]> measuredBreaks = [];
        private int measuredUnits;
        private ToolTip? diagnosticTooltip;
        private Point? tooltipPoint;
        internal WindowSelection? CompositionSelection { get; private set; }
        internal bool Composing => CompositionSelection.HasValue;
        internal bool NativeTyping { get; private set; }
        internal event Action? ScrollObserved;

        internal NativeText(HickoryEditor owner)
        {
            this.owner = owner;
            AccessibleName = "Source editor";
            Multiline = true;
            WordWrap = false;
            DetectUrls = false;
            AcceptsTab = true;
            HideSelection = false;
            ScrollBars = RichTextBoxScrollBars.Horizontal;
        }

        internal int TopLine => (int)SendMessage(Handle, GetFirstVisibleLine, 0, 0);
        internal int NativeLineCount => (int)SendMessage(Handle, GetLineCount, 0, 0);

        internal bool IsBackwardSelection => SelectionLength > 0 && ReadSelectionDirection(null);

        internal void SelectDirected(int start, int length, bool backward)
        {
            Select(start, length);
            if (length > 0) ReadSelectionDirection(backward);
        }

        // RichTextBox exposes sorted endpoints. The active end belongs to
        // the native RichEdit selection, including keyboard and mouse input.
        private bool ReadSelectionDirection(bool? writeBackward)
        {
            if (!IsHandleCreated) return false;
            nint ole = 0, document = 0, selection = 0;
            try
            {
                SendMessage(Handle, GetOleInterface, 0, ref ole);
                if (ole == 0 || Marshal.QueryInterface(ole, in TextDocumentInterface, out document) < 0 ||
                    Call<GetSelection>(document, GetTextSelectionSlot)(document, out selection) < 0 || selection == 0 ||
                    Call<GetSelectionFlags>(selection, GetSelectionFlagsSlot)(selection, out var flags) < 0)
                    return false;
                if (writeBackward is bool requested)
                {
                    var next = requested ? flags | StartActive : flags & ~StartActive;
                    if (next != flags && Call<SetSelectionFlags>(selection, SetSelectionFlagsSlot)(selection, next) >= 0)
                        flags = next;
                }
                return (flags & StartActive) != 0;
            }
            finally
            {
                if (selection != 0) Marshal.Release(selection);
                if (document != 0) Marshal.Release(document);
                if (ole != 0) Marshal.Release(ole);
            }
        }

        private static T Call<T>(nint pointer, int slot) where T : Delegate =>
            Marshal.GetDelegateForFunctionPointer<T>(Marshal.ReadIntPtr(Marshal.ReadIntPtr(pointer), slot * IntPtr.Size));

        internal void HideDiagnosticTooltip()
        {
            if (tooltipPoint is null) return;
            tooltipPoint = null;
            diagnosticTooltip?.Hide(this);
        }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            if (e.Button == MouseButtons.Left && (e.Clicks == 2 || ModifierKeys == Keys.Control) &&
                owner.ReadWorkspacePointer(e.Location) is { } hit && owner.FollowFileReference(hit.Offset)) return;
            base.OnMouseDown(e);
        }

        protected override void OnMouseHover(EventArgs e)
        {
            base.OnMouseHover(e);
            if (MouseButtons != MouseButtons.None) return;
            owner.WorkspaceHoverRequested?.Invoke();
            if (!owner.HasCurrentDiagnostics()) return;
            var point = PointToClient(MousePosition);
            var local = GetCharIndexFromPosition(point);
            var glyph = GetPositionFromCharIndex(local);
            if (!ClientRectangle.Contains(point) || point.Y < glyph.Y || point.Y >= glyph.Y + Font.Height ||
                point.X > glyph.X + Font.Height) return;
            var source = owner.window.Source(local);
            var label = owner.WorkspaceDiagnosticText(source);
            if (label.Length == 0) return;
            ShowSourceTooltip(label, point, true);
        }

        internal void ShowSourceTooltip(string label, Point point, bool pointer)
        {
            diagnosticTooltip ??= new ToolTip();
            tooltipPoint = point;
            diagnosticTooltip.Show(label, this, point.X, point.Y + (pointer ? Font.Height : 0), 6000);
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            if (tooltipPoint is { } point && point != e.Location) HideDiagnosticTooltip();
            owner.WorkspaceHoverPointerInvalidated?.Invoke();
            base.OnMouseMove(e);
        }

        protected override void OnMouseLeave(EventArgs e)
        {
            HideDiagnosticTooltip();
            owner.WorkspaceHoverPointerInvalidated?.Invoke();
            base.OnMouseLeave(e);
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing) diagnosticTooltip?.Dispose();
            base.Dispose(disposing);
        }

        internal Size ReadScrollPosition()
        {
            var point = new NativeSize();
            SendMessage(Handle, 0x04dd, 0, ref point); // EM_GETSCROLLPOS
            return new Size(point.Width, point.Height);
        }

        internal void RestoreHorizontalPosition(int horizontal)
        {
            var point = new NativeSize { Width = horizontal, Height = ReadScrollPosition().Height };
            SendMessage(Handle, 0x04de, 0, ref point); // EM_SETSCROLLPOS
        }

        internal LocalSpan VisibleCharacterRange(int length)
        {
            var line = TopLine;
            var count = NativeLineCount;
            if (line < 0 || line >= count) return new LocalSpan(0, length);
            var first = GetFirstCharIndexFromLine(line);
            if (first < 0 || first > length) return new LocalSpan(0, length);
            var low = line + 1;
            var high = count;
            while (low < high)
            {
                var middle = low + (high - low) / 2;
                var start = GetFirstCharIndexFromLine(middle);
                if (start < first || start > length) return new LocalSpan(first, length);
                if (GetPositionFromCharIndex(start).Y < ClientSize.Height) low = middle + 1;
                else high = middle;
            }
            var end = low < count ? GetFirstCharIndexFromLine(low) : length;
            return new LocalSpan(first, end >= first && end <= length ? end : length);
        }

        internal void PaintSourceColors(IReadOnlyList<(int Start, int Length, Color Color)> parts,
            Font? prose, IReadOnlyList<LocalSpan> literals)
        {
            var start = SelectionStart;
            var length = SelectionLength;
            var backward = IsBackwardSelection;
            var position = new NativeSize();
            SendMessage(Handle, 0x04dd, 0, ref position); // EM_GETSCROLLPOS
            var redraw = Visible;
            if (redraw) SendMessage(Handle, 0x000b, 0, 0); // WM_SETREDRAW
            try
            {
                SelectAll();
                SelectionColor = ForeColor;
                if (prose is not null)
                {
                    SelectionFont = prose;
                    foreach (var range in literals)
                    {
                        Select(range.Start, range.End - range.Start);
                        SelectionFont = Font;
                    }
                }
                foreach (var part in parts)
                {
                    Select(part.Start, part.Length);
                    SelectionColor = part.Color;
                }
            }
            finally
            {
                SelectDirected(start, length, backward);
                SendMessage(Handle, 0x04de, 0, ref position); // EM_SETSCROLLPOS
                if (redraw)
                {
                    SendMessage(Handle, 0x000b, 1, 0);
                    Invalidate();
                }
            }
        }

        internal void ShowLine(int line)
        {
            var delta = line - TopLine;
            if (delta != 0) SendMessage(Handle, ScrollLines, 0, delta);
        }

        internal Rectangle ReadFormattingRectangle()
        {
            var rectangle = new NativeRect();
            SendMessage(Handle, GetFormattingRectangle, 0, ref rectangle);
            return Rectangle.FromLTRB(rectangle.Left, rectangle.Top, rectangle.Right, rectangle.Bottom);
        }

        internal TextWindow WrapWindow(TextWindow window, SoftWrap mode, CodeWrapHandle? context)
        {
            if (!IsHandleCreated || RightToLeft == RightToLeft.Yes) return window;
            var width = ReadFormattingRectangle().Width;
            if (width < 24) return window;
            var geometry = (width, DeviceDpi, Font, mode);
            if (wrapGeometry != geometry || wrapContext != context)
            {
                wrapGeometry = geometry;
                wrapContext = context;
                measuredBreaks.Clear();
                measuredUnits = 0;
            }
            using var graphics = CreateGraphics();
            var font = Font.ToHfont();
            try
            {
                var dc = graphics.GetHdc();
                try
                {
                    var previous = SelectObject(dc, font);
                    if (previous == 0 || previous == -1) return window;
                    try
                    {
                        var spaces = mode == SoftWrap.Code ? 2 : 0;
                        var indent = spaces == 0 ? 0u : MeasurePrefix(dc, "  ", 2);
                        if (indent is not uint room || room >= width) return window;
                        return window.Wrap((line, source) =>
                        {
                            var key = (line, context is null ? (long?)null : source.Start);
                            if (measuredBreaks.TryGetValue(key, out var cached)) return cached;
                            var breaks = MeasureLine(dc, line, (uint)width, room, mode, context, source);
                            // Charge source UTF-16 and the two units occupied by
                            // each cached 32-bit break offset.
                            var charge = line.Length + 2 * breaks.Length;
                            while (measuredBreaks.Count >= 512 || measuredUnits + charge > 192 * 1024)
                            {
                                var oldest = measuredBreaks.First();
                                measuredUnits -= oldest.Key.Line.Length + 2 * oldest.Value.Length;
                                measuredBreaks.Remove(oldest.Key);
                            }
                            measuredBreaks.Add(key, breaks);
                            measuredUnits += charge;
                            return breaks;
                        }, spaces);
                    }
                    finally { SelectObject(dc, previous); }
                }
                finally { graphics.ReleaseHdc(dc); }
            }
            finally { DeleteObject(font); }
        }

        private static int[] MeasureLine(nint dc, string line, uint width, uint indent, SoftWrap mode,
            CodeWrapHandle? context, SourceSpan source)
        {
            if (line.AsSpan().IndexOfAny('\t', '\u2028', '\u2029') >= 0) return [];
            if (MeasurePrefix(dc, line, line.Length) is not uint total || total <= width) return [];
            var bidi = new ushort[line.Length];
            if (!GetStringType(2, line, line.Length, bidi) || Array.IndexOf(bidi, (ushort)2) >= 0) return [];
            var pixels = new int[line.Length];
            if (GetTextExtentExPoint(dc, line, line.Length, int.MaxValue, out var fit, pixels, out var size) &&
                fit > 0 && fit <= pixels.Length && size.Width == total &&
                MeasuredWrap.ScalarAdvances(line, pixels.AsSpan(0, fit), total) is { } advances)
                return MeasuredWrap.Breaks(line, advances, width, indent, mode, context, source);

            // Extents can be reported per UTF-16 unit or per Unicode scalar.
            // If neither mapping is valid, bound the total text reshaped by
            // the individual prefix queries, even on a densely broken line.
            var remaining = 2048 * 2048;
            return MeasuredWrap.Breaks(line, offset =>
            {
                remaining -= offset;
                return remaining >= 0 ? MeasurePrefix(dc, line, offset) : null;
            }, width, indent, mode, context, source);
        }

        private static uint? MeasurePrefix(nint dc, string line, int length) =>
            length == 0 ? 0u : GetTextExtentPoint32(dc, line, length, out var size) && size.Width >= 0
                ? (uint)size.Width : null;

        protected override bool ProcessCmdKey(ref Message message, Keys keys)
        {
            if (Composing) return base.ProcessCmdKey(ref message, keys);
            if (!owner.installing && owner.HandleSelectionGroupKey(keys)) return true;
            if (!owner.installing && owner.HandleWorkspaceLanguageKey(keys)) return true;
            if (keys == Keys.Back && owner.PairWorkspaceInput('\0')) return true;
            if (!owner.installing && (keys == (Keys.Control | Keys.Home) || keys == (Keys.Control | Keys.End)))
            {
                // RichEdit only knows the end of its bounded viewport text.
                owner.RevealSourceOffset(keys == (Keys.Control | Keys.End) ? owner.snapshot.Length : 0);
                return true;
            }
            if (TrySelectionShortcut(keys)) return true;
            if (keys == (Keys.Control | Keys.Z) || keys == (Keys.Control | Keys.Y)
                || keys == (Keys.Control | Keys.Shift | Keys.Z))
            {
                owner.ReplayHistory(keys == (Keys.Control | Keys.Z));
                return true;
            }
            return base.ProcessCmdKey(ref message, keys);
        }

        private bool TrySelectionShortcut(Keys keys)
        {
            if (owner.installing || Composing) return false;
            if (keys == (Keys.Control | Keys.A))
            {
                owner.SelectAllSource();
                return true;
            }
            return keys switch
            {
                (Keys.Control | Keys.C) or (Keys.Control | Keys.Insert) =>
                    owner.HandleSelectionCommand(SelectionCommand.Copy),
                (Keys.Control | Keys.X) or (Keys.Shift | Keys.Delete) =>
                    owner.HandleSelectionCommand(SelectionCommand.Cut),
                (Keys.Control | Keys.V) or (Keys.Shift | Keys.Insert) =>
                    owner.HandleSelectionCommand(SelectionCommand.Paste),
                Keys.Delete or Keys.Back => owner.HandleSelectionCommand(SelectionCommand.Delete),
                _ => false,
            };
        }

        private bool ReplaceSelectionWithCharacter(char value, int repeat)
        {
            var prior = pendingCharacter;
            pendingCharacter = null;
            var source = owner.snapshot;
            var group = owner.sourceSelections;
            var target = group?.Primary ?? owner.parked;
            if (owner.installing || target is not { } selected || (group is null && selected.Start == selected.End))
                return prior.HasValue && char.IsLowSurrogate(value);
            if (char.IsControl(value) && value is not ('\r' or '\n' or '\t')) return false;

            var key = new KeyPressEventArgs(value);
            OnKeyPress(key);
            if (key.Handled || owner.snapshot != source || owner.sourceSelections != group ||
                (group?.Primary ?? owner.parked) != selected || ReadOnly) return true;
            value = key.KeyChar;
            if (char.IsHighSurrogate(value))
            {
                pendingCharacter = (source, selected, value);
                return true;
            }
            var high = prior is { } pair && pair.Snapshot == source && pair.Selection == selected ? pair.High : (char?)null;
            var replacement = TextEdit.CommittedCharacter(source, selected.Start, value, high);
            if (replacement is null) return true;
            var text = repeat == 1 ? replacement : string.Concat(Enumerable.Repeat(replacement, repeat));
            if (group is null) return owner.ReplaceSelection(source, selected.Range, text, before: selected);
            owner.EditSourceSelections(text);
            return true;
        }

        protected override void WndProc(ref Message message)
        {
            if (owner is null) { base.WndProc(ref message); return; }
            const int mouseDown = 0x0201;
            const int keyDown = 0x0100;
            const int character = 0x0102;
            const int reflectedCommand = 0x2111; // WM_REFLECT + WM_COMMAND
            const int imeStart = 0x010d;
            const int imeEnd = 0x010e;
            const int imeComposition = 0x010f;
            const int cut = 0x0300;
            const int copy = 0x0301;
            const int paste = 0x0302;
            const int clear = 0x0303;
            const int wmUndo = 0x0304;
            const int emUndo = 0x00c7;
            const int emRedo = 0x0454;
            const int emCanUndo = 0x00c6;
            const int emCanRedo = 0x0455;
            const int paint = 0x000f;
            const int printClient = 0x0318;
            if (message.Msg is mouseDown or imeStart or imeComposition or 0x0008) pendingCharacter = null;
            if (message.Msg is mouseDown or imeStart or 0x0114 or 0x0115 or 0x020a) HideDiagnosticTooltip();
            if (message.Msg is mouseDown or imeStart or imeComposition or 0x0204) owner.ClearSourceSelections();
            if (message.Msg is mouseDown or imeStart) owner.WorkspaceCaretInvalidated?.Invoke();
            if (!owner.installing && !Composing && !ReadOnly && message.Msg == imeStart)
            {
                if (!owner.BeforeInput(pointer: false, direction: 0)) return;
                CompositionSelection = owner.Selection();
            }
            if (Composing)
            {
                if (message.Msg is wmUndo or emUndo or emRedo or emCanUndo or emCanRedo or cut or paste or clear)
                {
                    message.Result = 0;
                    return;
                }
                base.WndProc(ref message);
                if (Composing && (message.Msg is imeEnd or 0x0008))
                {
                    CompositionSelection = null;
                    owner.FinishComposition();
                    owner.WorkspaceCaretChanged?.Invoke();
                }
                return;
            }
            if (!owner.installing && (message.Msg is mouseDown or keyDown or character))
                owner.FlushPendingProjection();
            if (!owner.installing && message.Msg == character && message.WParam == 8 && ModifierKeys == Keys.None &&
                owner.HandleSelectionGroupKey(Keys.Back)) return;
            if (message.Msg == character && message.WParam == 8 && ModifierKeys == Keys.None &&
                (owner.PairWorkspaceInput('\0') || owner.HandleWrapBoundary(Keys.Back))) return;
            if (!owner.installing && owner.sourceSelections is null && message.Msg == character && (ushort)message.LParam == 1)
            {
                var typed = (char)(ushort)message.WParam;
                if (owner.workspaceCaretText?.Invoke(typed) == true || owner.PairWorkspaceInput(typed)) return;
            }
            if (message.Msg == character && ReplaceSelectionWithCharacter(
                (char)(ushort)message.WParam, Math.Max(1, (int)(ushort)message.LParam))) return;
            if (!owner.installing && message.Msg == keyDown)
            {
                var key = (Keys)(int)message.WParam;
                if (owner.HandleSelectionGroupKey(key | ModifierKeys) ||
                    owner.HandleWorkspaceLanguageKey(key | ModifierKeys) ||
                    (key == Keys.Back && ModifierKeys == Keys.None && owner.PairWorkspaceInput('\0')) ||
                    TrySelectionShortcut(key | ModifierKeys) ||
                    (ModifierKeys == Keys.None &&
                    ((key != Keys.Back && owner.HandleWrapBoundary(key)) || owner.MoveAcrossWindow(key)))) return;
            }
            var selectionCommand = message.Msg switch
            {
                cut => SelectionCommand.Cut,
                copy => SelectionCommand.Copy,
                paste => SelectionCommand.Paste,
                clear => SelectionCommand.Delete,
                character when message.WParam == 8 => SelectionCommand.Delete,
                _ => (SelectionCommand?)null,
            };
            if (selectionCommand is { } command && owner.HandleSelectionCommand(command)) return;
            if (message.Msg is wmUndo or emUndo or emRedo)
            {
                message.Result = owner.ReplayHistory(message.Msg != emRedo) ? 1 : 0;
                return;
            }
            if (message.Msg is emCanUndo or emCanRedo)
            {
                message.Result = owner.CanReplayHistory(message.Msg == emCanUndo) ? 1 : 0;
                return;
            }
            if (message.Msg is mouseDown or keyDown or character or imeComposition or cut or paste or clear)
            {
                var direction = message.Msg == character && message.WParam == 8 ? -1
                    : message.Msg == keyDown && message.WParam == (int)Keys.Delete ? 1 : 0;
                if (!owner.BeforeInput(message.Msg == mouseDown, direction)) return;
            }
            var typing = NativeTyping;
            // RichEdit reflects EN_CHANGE during WM_CHAR. The TextChanged
            // handler runs inside that reflection and needs the outer input kind.
            if (message.Msg != reflectedCommand)
                NativeTyping = message.Msg == character && (message.WParam == 8 || !char.IsControl((char)(ushort)message.WParam));
            try { base.WndProc(ref message); }
            finally { NativeTyping = typing; }
            if (message.Msg == mouseDown) owner.WorkspaceCaretChanged?.Invoke();
            if (message.Msg is 0x0114 or 0x0115 or 0x020a) ScrollObserved?.Invoke();
            if ((owner.peerCarets.Count > 0 || owner.occurrences.Length > 0 || owner.delimiters.Length > 0 ||
                 owner.inlayHints.Length > 0 || owner.diagnostics.Length > 0 || owner.sourceSelections is not null) &&
                IsHandleCreated && (message.Msg is paint or printClient))
            {
                using var graphics = message.Msg == printClient && message.WParam != 0
                    ? Graphics.FromHdc(message.WParam) : Graphics.FromHwnd(Handle);
                owner.PaintWorkspaceCaretMarks(graphics);
                owner.PaintSourceSelections(graphics);
                owner.PaintFileReferences(graphics);
                owner.PaintDiagnostics(graphics);
                owner.PaintPeerCarets(graphics);
                owner.PaintInlayHints(graphics);
            }
        }

        [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
        private static extern nint SendMessage(nint window, int message, nint wParam, nint lParam);
        [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
        private static extern nint SendMessage(nint window, int message, nint wParam, ref nint pointer);
        [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
        private static extern nint SendMessage(nint window, int message, nint wParam, ref NativeRect rectangle);

        [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
        private static extern nint SendMessage(nint window, int message, nint wParam, ref NativeSize position);

        [StructLayout(LayoutKind.Sequential)]
        private struct NativeRect { internal int Left, Top, Right, Bottom; }
        [StructLayout(LayoutKind.Sequential)]
        private struct NativeSize { internal int Width, Height; }

        [DllImport("gdi32.dll", ExactSpelling = true)]
        private static extern nint SelectObject(nint dc, nint handle);
        [DllImport("gdi32.dll", ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool DeleteObject(nint handle);
        [DllImport("gdi32.dll", EntryPoint = "GetTextExtentExPointW", CharSet = CharSet.Unicode, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GetTextExtentExPoint(nint dc, string text, int length, int maximum,
            out int fit, [Out] int[] advances, out NativeSize size);
        [DllImport("gdi32.dll", EntryPoint = "GetTextExtentPoint32W", CharSet = CharSet.Unicode, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GetTextExtentPoint32(nint dc, string text, int length, out NativeSize size);
        [DllImport("kernel32.dll", EntryPoint = "GetStringTypeW", CharSet = CharSet.Unicode, ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GetStringType(uint type, string text, int length, [Out] ushort[] classes);
    }
}
// Include this factory only in builds that package WebView2 and KaTeX.
#if HICK_EDITOR_WEBVIEW2
public static class KatexEquationPreview
{
    private const string PreviewHost = "hickory-equations.invalid";
    private const string PreviewPage = "https://" + PreviewHost + "/equation-preview.html";

    public static Func<string, Control?> CreateFactory(string? assetDirectory = null, bool inline = false)
    {
        var directory = Path.GetFullPath(assetDirectory ?? Path.Combine(AppContext.BaseDirectory, "HickoryEquation"));
        var installed = File.Exists(Path.Combine(directory, "equation-preview.html")) &&
            File.Exists(Path.Combine(directory, "katex.min.js")) && File.Exists(Path.Combine(directory, "katex.min.css"));
        return formula => installed ? CreateView(directory, formula, inline) : null;
    }

    private static WebView2 CreateView(string directory, string formula, bool inline)
    {
        var view = new WebView2 { Visible = false, TabStop = false, AllowExternalDrop = false };
        var mounted = false;
        view.ParentChanged += async (_, _) =>
        {
            if (mounted || view.Parent is null || view.IsDisposed) return;
            mounted = true;
            try
            {
                // A hidden child is not automatically given a native window.
                _ = view.Handle;
                await view.EnsureCoreWebView2Async();
                if (view.IsDisposed || view.Parent is null) return;
                var core = view.CoreWebView2;
                core.SetVirtualHostNameToFolderMapping(PreviewHost, directory, CoreWebView2HostResourceAccessKind.Deny);
                core.Settings.AreHostObjectsAllowed = false;
                core.Settings.IsWebMessageEnabled = false;
                core.Settings.IsStatusBarEnabled = false;
                core.Settings.AreDevToolsEnabled = false;
                core.Settings.AreBrowserAcceleratorKeysEnabled = false;
                var started = false;
                core.NavigationStarting += (_, request) =>
                {
                    if (started || request.Uri != PreviewPage) request.Cancel = true;
                    else started = true;
                };
                core.FrameNavigationStarting += (_, request) => request.Cancel = true;
                core.NewWindowRequested += (_, request) => request.Handled = true;
                core.PermissionRequested += (_, request) => request.State = CoreWebView2PermissionState.Deny;
                core.DownloadStarting += (_, request) => { request.Cancel = true; request.Handled = true; };
                core.ContextMenuRequested += (_, request) =>
                {
                    request.Handled = true;
                    view.ContextMenuStrip?.Show(view, request.Location);
                };
                core.ProcessFailed += (_, _) => { if (!view.IsDisposed) view.Visible = false; };
                core.NavigationCompleted += async (_, result) =>
                {
                    if (!result.IsSuccess || view.IsDisposed || core.Source != PreviewPage) return;
                    try
                    {
                        var argument = JsonSerializer.Serialize(formula);
                        var displayMode = inline ? "false" : "true";
                        var rendered = await core.ExecuteScriptAsync($"globalThis.renderEquation({argument}, {displayMode})");
                        if (!view.IsDisposed && rendered == "true") view.Visible = true;
                    }
                    catch (Exception error) when (Unavailable(error)) { }
                };
                core.Navigate(PreviewPage);
            }
            catch (Exception error) when (Unavailable(error)) { }
        };
        return view;
    }

    private static bool Unavailable(Exception error) =>
        error is WebView2RuntimeNotFoundException or InvalidOperationException or COMException;
}
#endif
