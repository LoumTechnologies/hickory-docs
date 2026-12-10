#if HICKORY_RUST_EDITOR
using System.Text;
using System.Text.Json;
using System.Net.WebSockets;
using System.Security.Cryptography;
using Hickory.Editor;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace HickorySimple;

internal sealed class NativeSourceBridge
{
    private const string Channel = "hickory-source";
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly Form owner;
    private readonly WebView2 view;
    private readonly CoreWebView2 core;
    private readonly Func<string, bool> isWorkspacePage;
    private readonly Dictionary<Guid, Pane> panes = [];
    private readonly Dictionary<Guid, Request> pendingOpens = [];
    private (Guid Page, bool Studio, bool Dark, int[]? Semantic) editorPalette;
    private (Guid Page, bool Sans) proseFont;
    private readonly bool collaboration = Environment.GetEnvironmentVariable("HICKORY_RUST_ROOM") == "1";

    private sealed record HoverProbe(long Revision, HickoryEditor.WorkspaceHoverTarget Target)
    {
        public bool Painted { get; set; }
    }

    private sealed class Pane(Guid page, HickoryEditor editor)
    {
        public Guid Page { get; } = page;
        public HickoryEditor Editor { get; } = editor;
        public CancellationTokenSource? Room { get; set; }
        public TaskCompletionSource<bool>? PendingAdmission { get; set; }
        public int AdmissionTicket { get; set; }
        public int Revision { get; set; }
        public long DeliveredRevision { get; set; }
        public long? LanguageCaret { get; set; }
        public long LanguageAnchor { get; set; }
        public bool LanguageLinked { get; set; }
        public long LanguageRevision { get; set; } = -1;
        public long ViewRevision { get; set; } = -1;
        public (long Anchor, long Caret) CommandSelection { get; set; }
        public int SelectionEpoch { get; set; }
        public int SourceCommandTicket { get; set; }
        public int PendingSourceCommandTicket { get; set; }
        public int HoverTicket { get; set; }
        public HoverProbe? Hover { get; set; }
        public HickoryEditor.WorkspaceView? LastView { get; set; }
        public Rectangle Occlusion { get; set; }
        public int LanguageSequence { get; set; }
        public bool LanguageQueued { get; set; }
        public bool OfferRequested { get; set; }
        public bool ChoicePending { get; set; }
        public bool Navigating { get; set; }
        public (long Revision, string Text)? BatchContinuation { get; set; }
        public CaretLanguagePopup? Popup { get; set; }
    }

    private sealed record Request(string Channel, string Operation, Guid Page, Guid Id, int Ticket,
        string? Text, long Revision, long Caret, bool ReadOnly, bool Markdown,
        int X, int Y, int Width, int Height, double Scale, string? Document, int Admission, bool Allow,
        long[][]? Ranges, int Sequence, string? Query, long Anchor, int[]? Colors, HickoryEditor.InlayHint[]? Hints,
        HickoryEditor.Diagnostic[]? Diagnostics);

    public string PageScript => Script.Replace("__HICKORY_ROOM__", collaboration ? "true" : "false", StringComparison.Ordinal);

    public NativeSourceBridge(Form owner, WebView2 view, Func<string, bool> isWorkspacePage)
    {
        this.owner = owner;
        this.view = view;
        this.isWorkspacePage = isWorkspacePage;
        core = view.CoreWebView2;
        core.Settings.IsWebMessageEnabled = true;
        core.WebMessageReceived += Receive;
        core.ContentLoading += (_, _) => Clear();
    }

    private void Receive(object? sender, CoreWebView2WebMessageReceivedEventArgs args)
    {
        if (owner.IsDisposed || !isWorkspacePage(args.Source) || !isWorkspacePage(core.Source)) return;
        Request? message;
        try { message = JsonSerializer.Deserialize<Request>(args.WebMessageAsJson, Json); }
        catch (JsonException) { return; }
        if (message is not { Channel: Channel } || message.Page == Guid.Empty) return;
        if (message.Operation == "proseFont" && message.Text is ("serif" or "sans"))
        {
            proseFont = (message.Page, message.Text == "sans");
            foreach (var current in panes.Values)
                if (current.Page == message.Page) current.Editor.SetMarkdownProseFont(proseFont.Sans);
            return;
        }
        if (message.Operation == "palette" && message.Text is ("classic" or "studio"))
        {
            editorPalette = (message.Page, message.Text == "studio", message.Allow, message.Colors);
            foreach (var current in panes.Values)
                if (current.Page == message.Page) ApplyEditorPalette(current.Editor, current.Page);
            return;
        }
        if (message.Operation == "applyReviewedDraftGroup")
        {
            Reply(message, ApplyReviewedDraftGroup(message));
            return;
        }
        if (message.Id == Guid.Empty) return;

        if (message.Operation is "open" or "openRoom")
        {
            _ = OpenAsync(message, args.Source);
            return;
        }
        if (!panes.TryGetValue(message.Id, out var pane) || pane.Page != message.Page)
        {
            if (message.Operation is "replace" or "applyCompletion") Reply(message, false);
            if (message.Operation == "minimapDensity") ReplyMinimapDensity(message, null);
            if (message.Operation == "applySelectionCommand") ReplySelectionCommand(message, -1);
            if (message.Operation == "close" && pendingOpens.TryGetValue(message.Id, out var pending) && pending.Page == message.Page)
            {
                pendingOpens.Remove(message.Id);
                Reply(pending, false);
            }
            return;
        }
        switch (message.Operation)
        {
            case "replace":
                var replaced = message.Text is { } source &&
                    pane.Editor.SynchronizeWorkspaceSource(message.Revision, source, message.Caret);
                if (replaced)
                {
                    ClearHover(message.Id, pane);
                    pane.DeliveredRevision = pane.Editor.WorkspaceRevision;
                    DismissCaret(message.Id, pane);
                    QueueCaret(message.Id, pane);
                }
                Reply(message, replaced);
                break;
            case "place":
                var previousBounds = pane.Editor.Bounds;
                Place(pane.Editor, message);
                if (pane.Editor.Bounds != previousBounds) ClearHover(message.Id, pane);
                UpdateOcclusion(pane);
                PlaceCaretPopup(pane);
                QueueCaret(message.Id, pane);
                break;
            case "occlude":
                pane.Occlusion = PixelBounds(message);
                UpdateOcclusion(pane);
                break;
            case "minimapDensity":
                ReplyMinimapDensity(message, CurrentMinimapRevision(pane, message.Revision)
                    ? pane.Editor.ReadMinimapDensity(message.Width) : null);
                break;
            case "scrollMinimap":
                if (pane.Editor.Visible && CurrentMinimapRevision(pane, message.Revision) &&
                    pane.Editor.ScrollWorkspaceMinimap(message.Caret, message.Allow)) QueueCaret(message.Id, pane);
                break;
            case "reveal":
                Reply(message, RevealWorkspaceSelection(message, pane));
                break;
            case "applyReviewedDraft":
                Reply(message, ApplyReviewedDraft(message, pane));
                break;
            case "sourcePairPath":
                if (message.Text is { } path) pane.Editor.SetWorkspaceSourcePairPath(path);
                break;
            case "readOnly":
                if (pane.Room is null) pane.Editor.ReadOnly = message.ReadOnly;
                break;
            case "authorship":
                var revision = pane.Room is null ? pane.Editor.WorkspaceRevision : pane.Revision;
                if (message.Revision == revision && message.Ranges is { } ranges)
                    pane.Editor.PresentAuthorship(ranges);
                break;
            case "semanticColors":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Ranges is { } semantic)
                    pane.Editor.PresentSemanticColors(message.Revision, semantic);
                break;
            case "inlayHints":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Hints is { } hints)
                    pane.Editor.PresentInlayHints(message.Revision, hints);
                break;
            case "fileReferences":
                if (message.Revision == (pane.Room is null ? pane.DeliveredRevision : pane.Revision) && message.Ranges is { } references)
                    pane.Editor.PresentFileReferences(pane.Editor.WorkspaceRevision, references);
                break;
            case "diagnostics":
                if (pane.Room is null && message.Revision == pane.DeliveredRevision && message.Diagnostics is { } diagnostics)
                    pane.Editor.PresentDiagnostics(message.Revision, diagnostics);
                break;
            case "find":
                if (pane.Editor.Visible) pane.Editor.OpenFind();
                break;
            case "requestSourceCommand":
                if (message.Query is { } command) RequestSourceCommand(message.Id, pane, command);
                break;
            case "applySelectionCommand":
                ReplySelectionCommand(message, ApplySelectionCommand(message, pane));
                break;
            case "requestCompletion":
                if (pane.Room is null && pane.Editor.Visible && !pane.Editor.ReadOnly)
                {
                    pane.Editor.FocusWorkspaceSource();
                    ReportCaret(message.Id, pane, "explicit");
                }
                break;
            case "caretLanguage":
                PresentCaretLanguage(message, pane);
                break;
            case "sourceHover":
                if (pane.Hover is { } hover && hover.Revision == message.Revision && pane.HoverTicket == message.Sequence &&
                    pane.DeliveredRevision == hover.Revision && pane.Editor.WorkspaceRevision == hover.Revision &&
                    message.Text is { Length: <= 8192 } documentation)
                    hover.Painted |= pane.Editor.PresentWorkspaceHover(hover.Target, documentation);
                break;
            case "requestNavigation":
                if (pane.Room is null && pane.Editor.Visible && message.Query is { Length: <= 32 } query &&
                    message.Text is { Length: <= 4096 } text)
                {
                    pane.Editor.FocusWorkspaceSource();
                    ReportCaret(message.Id, pane, "navigation:" + query, text);
                }
                break;
            case "applyCompletion":
                Reply(message, ApplyCaretCompletion(message, pane));
                break;
            case "admitRoom":
                if (pane.AdmissionTicket == message.Admission) pane.PendingAdmission?.TrySetResult(message.Allow);
                break;
            case "close":
                panes.Remove(message.Id);
                Close(pane);
                break;
        }
    }

    private async Task OpenAsync(Request message, string origin)
    {
        var live = message.Operation == "openRoom";
        if (message.Text is not { } source || panes.ContainsKey(message.Id) || pendingOpens.ContainsKey(message.Id)
            || live && (!collaboration || message.Document is not { Length: > 0 and <= 256 }))
        {
            Reply(message, false);
            return;
        }
        pendingOpens.Add(message.Id, message);
        bool Current() => !owner.IsDisposed && !owner.Disposing && !view.IsDisposed &&
            pendingOpens.TryGetValue(message.Id, out var pending) && ReferenceEquals(pending, message) &&
            isWorkspacePage(origin) && isWorkspacePage(core.Source);

        try
        {
            using var prepared = await Task.Run(() =>
            {
                if (live && Utf8.GetByteCount(source) > 4 * 1024 * 1024) return null;
                return HickoryEditor.PrepareSource(Utf8.GetBytes(source),
                    live ? (uint)RandomNumberGenerator.GetInt32(1, int.MaxValue) : null);
            });
            if (!Current()) return;
            if (prepared is null) { Reply(message, false); return; }
            var editor = prepared.Mount();
            var mounted = false;
            try { mounted = Mount(message, live, editor); }
            finally
            {
                if (!mounted)
                {
                    if (panes.Remove(message.Id, out var pane)) Close(pane);
                    else editor.Dispose();
                }
            }
            Reply(message, mounted);
        }
        catch (Exception error) when (error is ArgumentException or InvalidOperationException or DllNotFoundException or EntryPointNotFoundException or NotSupportedException)
        {
            if (Current()) Reply(message, false);
        }
        finally
        {
            if (pendingOpens.TryGetValue(message.Id, out var pending) && ReferenceEquals(pending, message))
                pendingOpens.Remove(message.Id);
        }
    }

    private void ApplyEditorPalette(HickoryEditor editor, Guid page)
    {
        var studio = editorPalette.Page == page && editorPalette.Studio;
        var dark = editorPalette.Page == page && editorPalette.Dark;
        if (SystemInformation.HighContrast)
        {
            editor.SetSourceColors(SystemColors.Window, SystemColors.WindowText);
            return;
        }
        var background = studio ? (dark ? 0x202632 : 0xf6f8fa) : (dark ? 0x1e1e1e : 0xffffff);
        var foreground = studio ? (dark ? 0xe2e8f0 : 0x24292f) : (dark ? 0xd4d4d4 : 0x202020);
        editor.SetSourceColors(Color.FromArgb(background | unchecked((int)0xff000000)),
            Color.FromArgb(foreground | unchecked((int)0xff000000)), editorPalette.Page == page ? editorPalette.Semantic : null);
    }

    private bool Mount(Request message, bool live, HickoryEditor editor)
    {
        editor.Visible = false;
        editor.Font = new Font("Consolas", 10f);
        ApplyEditorPalette(editor, message.Page);
        if (!live) editor.ReadOnly = true;
        owner.Controls.Add(editor);
        if (!editor.RevealSourceOffset(message.Caret)) return false;
        var pane = new Pane(message.Page, editor);
        panes.Add(message.Id, pane);
        editor.Enter += (_, _) => Post(new { channel = Channel, kind = "sourceFocused", pane.Page, message.Id });
        editor.FileReferenceRequested += offset => Post(new { channel = Channel, kind = "fileReferenceRequested",
            pane.Page, message.Id, revision = pane.Room is null ? pane.DeliveredRevision : pane.Revision, offset });
        editor.WorkspaceCaretChanged += () =>
        {
            if (editor.ReadWorkspaceView() is { } view) ObserveCommandSelection(pane, view);
            ClearHover(message.Id, pane);
            QueueCaret(message.Id, pane);
        };
        if (!live)
        {
            editor.WorkspaceCaretInvalidated += () =>
            {
                pane.PendingSourceCommandTicket = 0;
                ClearHover(message.Id, pane);
                DismissCaret(message.Id, pane);
            };
            editor.WorkspaceHoverRequested += () => RequestHover(message.Id, pane, pointer: true);
            editor.WorkspaceHoverPointerInvalidated += () =>
            {
                if (pane.Hover is { Target.Pointer: true } hover && editor.ReadWorkspaceHover(pointer: true) != hover.Target)
                    ClearHover(message.Id, pane);
            };
            editor.SetWorkspaceCaretKeyHandler(keys => HandleCaretKey(message.Id, pane, keys));
            editor.SetWorkspaceCaretTextHandler(text => CommitCaretCharacter(message.Id, pane, text));
            editor.WorkspaceEditDelivered += (edit, keyboard) =>
            {
                if (edit.Batch is { } edits)
                    Post(new { channel = Channel, kind = "batchEdit", message.Page, message.Id, edit.BaseRevision, edits, edit.Caret });
                else
                    Post(new { channel = Channel, kind = "edit", message.Page, message.Id,
                        edit.BaseRevision, edit.Start, edit.End, edit.Text });
                ClearHover(message.Id, pane);
                pane.DeliveredRevision = edit.BaseRevision + 1;
                var continuation = pane.BatchContinuation;
                pane.BatchContinuation = null;
                if (editor.WorkspaceRevision == pane.DeliveredRevision)
                {
                    if (edit.Batch is not null && continuation is { } committed && committed.Revision == edit.BaseRevision)
                        ReportCaret(message.Id, pane, "typed", committed.Text);
                    else
                        ReportCaret(message.Id, pane, keyboard ? "typed" : "caret", edit.Text);
                }
            };
        }
        var wrapping = Environment.GetEnvironmentVariable("HICKORY_RUST_WRAP");
        if (wrapping == "code") editor.SetSoftWrap(SoftWrap.Code);
        if (wrapping == "prose") editor.SetSoftWrap(SoftWrap.Prose);
        if (message.Markdown)
        {
            editor.ConfigureMarkdownPreviews(true, KatexEquationPreview.CreateFactory(),
                KatexEquationPreview.CreateFactory(inline: true));
            editor.SetMarkdownProseFont(proseFont.Page == message.Page && proseFont.Sans);
        }
        if (live)
        {
            _ = editor.Handle;
            pane.Room = new CancellationTokenSource();
            editor.ReplicaSourceEdited += edits =>
            {
                Post(new { channel = Channel, kind = "roomEdit", message.Page, message.Id, revision = pane.Revision++, edits });
                QueueCaret(message.Id, pane);
            };
            _ = RunRoom(message, pane);
        }
        return true;
    }

    private sealed record CaretRow(string Label, string Detail, string Info, int? Kind = null);
    private sealed record CaretHint(string Label, int[]? Active);
    private sealed record CaretReading(CaretRow[]? Rows, CaretHint? Hint, CaretCommits? Commits = null,
        HickoryEditor.Occurrence[]? Occurrences = null, bool Navigation = false, long[][]? Delimiters = null);
    private sealed record CompletionEdit(long From, long To, string Text);
    private sealed record CompletionBatch(CompletionEdit[]? Edits, long Caret, string? Typed, WorkspaceLinkedField[]? Fields = null);
    private sealed record CaretCommits(int Index, Dictionary<string, CompletionBatch>? Plans);

    private sealed class CaretLanguagePopup : Panel
    {
        private readonly PassiveList offers;
        private readonly PassiveText signature = new()
        {
            AccessibleName = "Call signature", ReadOnly = true, ScrollBars = RichTextBoxScrollBars.None,
            TabStop = false, BorderStyle = BorderStyle.None,
        };
        private readonly Label documentation = new() { AutoEllipsis = true };
        private CaretRow[] rows = [];
        private CaretCommits? commits;

        public CaretLanguagePopup(HickoryEditor editor, Action<int> choose)
        {
            Visible = false;
            AccessibleRole = AccessibleRole.Grouping;
            BorderStyle = BorderStyle.FixedSingle;
            SetStyle(ControlStyles.Selectable, false);
            BackColor = SystemColors.Window;
            ForeColor = SystemColors.WindowText;
            offers = new PassiveList(choose) { AccessibleName = "Completions", IntegralHeight = false, TabStop = false };
            offers.DrawMode = DrawMode.OwnerDrawFixed;
            offers.HorizontalScrollbar = true;
            offers.DrawItem += (_, e) =>
            {
                if (e.Index < 0 || e.Index >= rows.Length) return;
                e.DrawBackground();
                var row = rows[e.Index];
                var color = (e.State & DrawItemState.Selected) != 0 ? SystemColors.HighlightText : row.Kind switch
                {
                    2 or 3 or 4 => Color.Purple,
                    5 or 6 or 10 or 21 => Color.RoyalBlue,
                    7 or 8 or 13 or 22 or 25 => Color.Teal,
                    _ => SystemColors.WindowText
                };
                TextRenderer.DrawText(e.Graphics, offers.Items[e.Index]?.ToString() ?? "", e.Font ?? offers.Font,
                    e.Bounds, color, TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine);
                e.DrawFocusRectangle();
            };
            Controls.AddRange([signature, offers, documentation]);
            editor.Controls.Add(this);
            offers.SelectedIndexChanged += (_, _) => UpdateDocumentation();
        }

        public void Present(CaretReading reading)
        {
            offers.AccessibleName = reading.Navigation ? "Source locations" : "Completions";
            signature.AccessibleName = reading.Navigation ? "Location query status" : "Call signature";
            commits = reading.Commits;
            var next = reading.Rows ?? [];
            if (!rows.SequenceEqual(next))
            {
                var previous = offers.SelectedIndex;
                rows = next;
                offers.BeginUpdate();
                try
                {
                    offers.Items.Clear();
                    foreach (var row in rows)
                        offers.Items.Add(string.IsNullOrEmpty(row.Detail) ? row.Label : row.Label + "  " + row.Detail);
                    if (rows.Length > 0) offers.SelectedIndex = Math.Clamp(previous, 0, rows.Length - 1);
                }
                finally { offers.EndUpdate(); }
            }
            offers.Visible = rows.Length > 0;
            UpdateDocumentation();

            signature.Clear();
            signature.Text = reading.Hint?.Label ?? "";
            string? activeParameter = null;
            signature.SelectAll();
            signature.SelectionFont = signature.Font;
            signature.Select(0, 0);
            if (reading.Hint?.Active is [var start, var end] && start >= 0 && end > start && end <= signature.TextLength)
            {
                signature.Select(start, end - start);
                using var emphasis = new Font(signature.Font, FontStyle.Bold);
                signature.SelectionFont = emphasis;
                signature.Select(0, 0);
                activeParameter = signature.Text.Substring(start, end - start);
            }
            // RichEdit's auxiliary HelpText is not consistent across UI
            // Automation providers. Name the native popup group after its
            // signature and active argument without shifting focus.
            var popupName = reading.Navigation ? "Source locations" : "Completions";
            if (!reading.Navigation && signature.TextLength > 0)
                popupName = "Call signature. " + signature.Text +
                  (activeParameter is null ? "" : ". Active parameter " + activeParameter);
            if (AccessibleName != popupName)
            {
                AccessibleName = popupName;
                AccessibilityNotifyClients(AccessibleEvents.NameChange, -1);
            }
            signature.BackColor = BackColor;
        }

        private void UpdateDocumentation()
        {
            var index = offers.SelectedIndex;
            documentation.Text = Contains(index) ? rows[index].Info : "";
        }

        public int Index => offers.SelectedIndex;
        public bool Contains(int index) => index >= 0 && index < rows.Length;
        public void MoveSelection(int step) => offers.SelectedIndex = (Index + step + rows.Length) % rows.Length;

        public CompletionBatch? CommitPlan(char character) => Contains(Index) && commits?.Index == Index
            ? commits.Plans?.GetValueOrDefault(character.ToString()) : null;

        public void Place(Rectangle caret)
        {
            var area = Parent!.ClientSize;
            if (area.Width < 40 || area.Height < 40 || rows.Length == 0 && signature.TextLength == 0) { Hide(); return; }
            var inset = 5 * DeviceDpi / 96;
            var width = Math.Min(360 * DeviceDpi / 96, area.Width);
            var bodyWidth = width - 2 * inset;
            var top = inset;
            if (signature.TextLength > 0)
            {
                var measured = TextRenderer.MeasureText(signature.Text, signature.Font, new Size(bodyWidth, 0), TextFormatFlags.WordBreak);
                var height = Math.Min(measured.Height + 5, Font.Height * 3);
                signature.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            signature.Visible = signature.TextLength > 0;
            if (rows.Length > 0)
            {
                var height = Math.Min(6, rows.Length) * offers.ItemHeight + 3;
                offers.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            offers.Visible = rows.Length > 0;
            documentation.Visible = !string.IsNullOrWhiteSpace(documentation.Text);
            if (documentation.Visible)
            {
                var measured = TextRenderer.MeasureText(documentation.Text, documentation.Font, new Size(bodyWidth, 0), TextFormatFlags.WordBreak);
                var height = Math.Min(measured.Height + 4, Font.Height * 4);
                documentation.SetBounds(inset, top, bodyWidth, height);
                top += height + inset;
            }
            var bounded = Math.Min(top + 2, area.Height);
            var below = caret.Bottom + 1;
            var preferred = below + bounded <= area.Height ? below : caret.Top - bounded;
            SetBounds(Math.Clamp(caret.Left, 0, area.Width - width), Math.Clamp(preferred, 0, area.Height - bounded), width, bounded);
            BringToFront();
            Show();
        }

        private sealed class PassiveList : ListBox
        {
            private readonly Action<int> choose;

            public PassiveList(Action<int> choose)
            {
                this.choose = choose;
                SetStyle(ControlStyles.Selectable, false);
            }
            protected override void WndProc(ref Message message)
            {
                if (message.Msg == 0x0201) // WM_LBUTTONDOWN
                {
                    var packed = (int)message.LParam;
                    var index = IndexFromPoint(new Point((short)packed, (short)(packed >> 16)));
                    if (index >= 0) choose(index);
                    return;
                }
                base.WndProc(ref message);
            }
        }

        private sealed class PassiveText : RichTextBox
        {
            public PassiveText() => SetStyle(ControlStyles.Selectable, false);
            protected override void WndProc(ref Message message)
            {
                if (message.Msg != 0x0201) base.WndProc(ref message);
            }
        }
    }

    private bool CurrentCaret(Pane pane, long revision, int sequence, bool includeLinked = false) =>
        pane.Room is null && pane.DeliveredRevision == revision && pane.Editor.WorkspaceRevision == revision &&
        pane.LanguageRevision == revision && pane.LanguageSequence == sequence && pane.LanguageCaret is long caret &&
        pane.Editor.ReadWorkspaceCaret(includeLinked) is { } native && native.Offset == caret &&
        native.Linked == pane.LanguageLinked && native.Anchor == pane.LanguageAnchor;

    private bool RevealWorkspaceSelection(Request request, Pane pane)
    {
        if (pane.Room is not null || !pane.Editor.Visible || request.Revision != pane.DeliveredRevision ||
            request.Text is not { Length: <= 1024 } saved) return false;
        HickoryEditor.WorkspaceView? reading = null;
        if (saved.Length != 0)
        {
            try { reading = JsonSerializer.Deserialize<HickoryEditor.WorkspaceView>(saved, Json); }
            catch (JsonException) { return false; }
        }
        if (!pane.Editor.RevealWorkspaceSelection(request.Revision, request.Anchor, request.Caret, reading)) return false;
        if (pane.Editor.ReadWorkspaceView() is { } after) ObserveCommandSelection(pane, after);
        DismissCaret(request.Id, pane);
        pane.Editor.FocusWorkspaceSource();
        QueueCaret(request.Id, pane);
        return true;
    }

    private static void PlaceCaretPopup(Pane pane)
    {
        if (pane.Popup is null) return;
        if (pane.Editor.ReadWorkspaceCaret(includeLinked: true) is { } native && native.Offset == pane.LanguageCaret &&
            pane.LanguageRevision == pane.Editor.WorkspaceRevision && native.Linked == pane.LanguageLinked &&
            native.Anchor == pane.LanguageAnchor)
            pane.Popup.Place(native.Bounds);
        else
            pane.Popup.Hide();
    }

    private void DismissCaret(Guid id, Pane pane)
    {
        pane.Editor.ClearWorkspaceCaretMarks();
        pane.Popup?.Hide();
        if (pane.LanguageCaret is null) return;
        pane.LanguageCaret = null;
        pane.LanguageLinked = false;
        pane.ChoicePending = pane.OfferRequested = false;
        pane.Navigating = false;
        Post(new { channel = Channel, kind = "caretLanguage", pane.Page, id,
            revision = pane.Editor.WorkspaceRevision, sequence = ++pane.LanguageSequence, caret = -1, reason = "dismiss", typed = "" });
    }

    private void QueueCaret(Guid id, Pane pane)
    {
        if (pane.LanguageQueued || !pane.Editor.IsHandleCreated || pane.Editor.IsDisposed) return;
        pane.LanguageQueued = true;
        pane.Editor.BeginInvoke(() =>
        {
            pane.LanguageQueued = false;
            if (!panes.TryGetValue(id, out var current) || current != pane) return;
            if (pane.Room is null) ReportCaret(id, pane);
            else ReportSourceView(id, pane, pane.Revision);
        });
    }

    private static bool CurrentMinimapRevision(Pane pane, long revision) =>
        pane.Room is null ? pane.DeliveredRevision == revision && pane.Editor.WorkspaceRevision == revision : pane.Revision == revision;

    private void ReportSourceView(Guid id, Pane pane, long revision)
    {
        if (pane.Editor.ReadWorkspaceView() is not { } reading || (pane.ViewRevision == revision && pane.LastView == reading)) return;
        pane.ViewRevision = revision;
        pane.LastView = reading;
        Post(new { channel = Channel, kind = "sourceView", pane.Page, id, revision, view = reading });
    }

    private void ReportCaret(Guid id, Pane pane, string reason = "caret", string typed = "")
    {
        if (pane.Editor.WorkspaceRevision != pane.DeliveredRevision) return;
        var revision = pane.Editor.WorkspaceRevision;
        ReportSourceView(id, pane, revision);
        if (pane.Editor.ReadWorkspaceCaret(includeLinked: true) is not { } native) { DismissCaret(id, pane); return; }
        if (reason == "caret" && pane.LanguageCaret == native.Offset && pane.LanguageRevision == revision &&
            pane.LanguageLinked == native.Linked && pane.LanguageAnchor == native.Anchor)
        {
            PlaceCaretPopup(pane);
            return;
        }
        pane.Editor.ClearWorkspaceCaretMarks();
        if (pane.Popup is { } popup)
        {
            popup.Present(new(null, null));
            popup.Hide();
        }
        pane.LanguageCaret = native.Offset;
        pane.LanguageAnchor = native.Anchor;
        pane.LanguageLinked = native.Linked;
        pane.LanguageRevision = revision;
        pane.ChoicePending = false;
        var explicitLinked = native.Linked && reason == "explicit";
        pane.OfferRequested = explicitLinked || (!native.Linked && reason != "caret");
        pane.Navigating = !native.Linked && reason.StartsWith("navigation:", StringComparison.Ordinal);
        Post(new { channel = Channel, kind = "caretLanguage", pane.Page, id,
            revision, sequence = ++pane.LanguageSequence, caret = native.Offset,
            reason = explicitLinked ? "linkedExplicit" : native.Linked ? "linked" : reason,
            typed = explicitLinked ? pane.Editor.ReadWorkspaceLinkedCompletion() : native.Linked ? "" : typed });
    }

    private void PresentCaretLanguage(Request request, Pane pane)
    {
        if (request.Text is not { Length: <= 1_048_576 } content ||
            !CurrentCaret(pane, request.Revision, request.Sequence, includeLinked: true)) return;
        CaretReading? reading;
        try { reading = JsonSerializer.Deserialize<CaretReading>(content, Json); }
        catch (JsonException) { return; }
        if (reading is null || reading.Rows is { Length: > 160 } || reading.Rows?.Any(row => row?.Label is null) == true) return;
        if (pane.LanguageLinked && (reading.Rows is null || (!pane.OfferRequested && reading.Rows.Length != 0) ||
                reading.Commits is not null || reading.Navigation)) return;
        if (reading.Occurrences is { } marks)
        {
            if (!pane.Editor.SetWorkspaceOccurrences(request.Revision, pane.LanguageCaret!.Value, marks)) return;
        }
        if (reading.Delimiters is { } delimiters)
        {
            if (delimiters.Length > 2 || delimiters.Any(row => row is not { Length: 3 } || row[2] is < 1 or > 2) ||
                !pane.Editor.SetWorkspaceDelimiters(request.Revision, pane.LanguageCaret!.Value,
                    delimiters.Select(row => new HickoryEditor.Occurrence(row[0], row[1], (int)row[2])).ToArray())) return;
        }
        if (reading.Rows is null) return;
        pane.Popup ??= new CaretLanguagePopup(pane.Editor, index => ChooseCaretRow(request.Id, pane, index, insert: true));
        pane.Popup.Present(reading);
        PlaceCaretPopup(pane);
    }

    private void ChooseCaretRow(Guid id, Pane pane, int index, bool insert)
    {
        var revision = pane.Editor.WorkspaceRevision;
        var sequence = pane.LanguageSequence;
        if (pane.Popup is not { } popup || !popup.Contains(index) || pane.ChoicePending ||
            (!pane.Navigating && pane.Editor.ReadOnly) ||
            !CurrentCaret(pane, revision, sequence, pane.OfferRequested)) return;
        pane.ChoicePending = true;
        popup.Present(new(null, null));
        popup.Hide();
        Post(new { channel = Channel, kind = "completionChosen", pane.Page, id, revision, sequence, index, insert });
    }

    private bool ApplyCaretCompletion(Request request, Pane pane)
    {
        if (!pane.ChoicePending || pane.Navigating || request.Text is not { Length: <= 8_388_608 } content ||
            !CurrentCaret(pane, request.Revision, request.Sequence, pane.OfferRequested)) return false;
        pane.ChoicePending = false;
        CompletionEdit[]? edits;
        WorkspaceLinkedField[]? fields = null;
        WorkspaceLinkedCompletion? linked = null;
        try
        {
            using var payload = JsonDocument.Parse(content);
            var root = payload.RootElement;
            if (root.ValueKind == JsonValueKind.Array)
                edits = root.Deserialize<CompletionEdit[]>(Json);
            else if (root.ValueKind == JsonValueKind.Object && root.TryGetProperty("edits", out var rows) &&
                root.TryGetProperty("fields", out var ranges))
            {
                edits = rows.Deserialize<CompletionEdit[]>(Json);
                fields = ranges.Deserialize<WorkspaceLinkedField[]>(Json);
                if (fields is not { Length: > 0 and <= 4096 }) return false;
                if (root.TryGetProperty("linked", out var state)) linked = state.Deserialize<WorkspaceLinkedCompletion>(Json);
            }
            else return false;
        }
        catch (JsonException) { return false; }
        if (pane.LanguageLinked != (linked is not null)) return false;
        return ApplyCaretEdits(request.Id, pane, request.Revision, edits, request.Caret, fields: fields, linked: linked);
    }

    private bool ApplyReviewedDraft(Request request, Pane pane)
    {
        if (pane.Room is not null || request.Revision != pane.DeliveredRevision ||
            !pane.Editor.Visible || request.Text is not { } text) return false;
        CompletionEdit[]? edits;
        (long Anchor, long Caret)? target = null;
        try
        {
            using var payload = JsonDocument.Parse(text);
            if (payload.RootElement.ValueKind != JsonValueKind.Object ||
                !payload.RootElement.TryGetProperty("edits", out var rows)) return false;
            if (payload.RootElement.TryGetProperty("commandTicket", out var commandTicket))
            {
                if (commandTicket.ValueKind != JsonValueKind.Number || !commandTicket.TryGetInt32(out var ticket) ||
                    ticket <= 0 || pane.PendingSourceCommandTicket != ticket) return false;
                pane.PendingSourceCommandTicket = 0;
            }
            edits = rows.Deserialize<CompletionEdit[]>(Json);
            var hasAnchor = payload.RootElement.TryGetProperty("anchor", out var anchor);
            var hasCaret = payload.RootElement.TryGetProperty("caret", out var caret);
            if (hasAnchor || hasCaret)
            {
                if (!hasAnchor || !hasCaret || anchor.ValueKind != JsonValueKind.Number || caret.ValueKind != JsonValueKind.Number ||
                    !anchor.TryGetInt64(out var start) || !caret.TryGetInt64(out var end)) return false;
                target = (start, end);
            }
        }
        catch (JsonException) { return false; }
        if (edits is not { Length: > 0 and <= 10_000 } || edits.Any(edit => edit?.Text is null) ||
            !pane.Editor.ApplyReviewedWorkspaceSource(request.Revision, request.Anchor, request.Caret,
                edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray(), target)) return false;
        DismissCaret(request.Id, pane);
        QueueCaret(request.Id, pane);
        return true;
    }

    private sealed record ReviewedDraft(Guid Id, long Revision, long Anchor, long Caret, CompletionEdit[]? Edits);

    private bool ApplyReviewedDraftGroup(Request request)
    {
        if (request.Text is not { } content) return false;
        ReviewedDraft[]? targets;
        try { targets = JsonSerializer.Deserialize<ReviewedDraft[]>(content, Json); }
        catch (JsonException) { return false; }
        if (targets is not { Length: > 0 and <= 64 }) return false;
        var prepared = new List<(ReviewedDraft Target, Pane Pane, HickoryEditor.PreparedWorkspaceDraft Draft)>();
        var seen = new HashSet<Guid>();
        try
        {
            foreach (var target in targets)
            {
                if (target?.Edits is not { Length: > 0 and <= 10_000 } edits || edits.Any(edit => edit?.Text is null) ||
                    !seen.Add(target.Id) || !panes.TryGetValue(target.Id, out var pane) || pane.Page != request.Page ||
                    pane.Room is not null || !pane.Editor.Visible || pane.DeliveredRevision != target.Revision) return false;
                var draft = pane.Editor.PrepareReviewedDraft(target.Revision, target.Anchor, target.Caret,
                    edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray());
                if (draft is null) return false;
                prepared.Add((target, pane, draft));
            }

            foreach (var entry in prepared) entry.Draft.Publish();
            foreach (var (target, pane, _) in prepared)
            {
                pane.DeliveredRevision = pane.Editor.WorkspaceRevision;
                DismissCaret(target.Id, pane);
                QueueCaret(target.Id, pane);
            }
            return true;
        }
        finally
        {
            foreach (var entry in prepared) entry.Draft.Dispose();
        }
    }

    private bool ApplyCaretEdits(Guid id, Pane pane, long revision, CompletionEdit[]? edits, long caret, string typed = "",
        WorkspaceLinkedField[]? fields = null, WorkspaceLinkedCompletion? linked = null)
    {
        if (edits is null || edits.Length > 10_000 || edits.Any(edit => edit?.Text is null) || fields is { Length: 0 or > 4096 }) return false;
        var replacements = edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray();
        var accepted = linked is not null && fields is not null
            ? pane.Editor.ContinueWorkspaceCompletion(revision, pane.LanguageAnchor, pane.LanguageCaret!.Value, replacements, caret, fields, linked)
            : pane.Editor.CompleteWorkspaceSource(revision, pane.LanguageCaret!.Value, replacements, caret, fields);
        if (!accepted) return false;
        var changed = pane.Editor.WorkspaceRevision != revision;
        if (typed.Length != 0 && changed) pane.BatchContinuation = (revision, typed);
        DismissCaret(id, pane);
        if (typed.Length != 0 && !changed) ReportCaret(id, pane, "typed", typed);
        else QueueCaret(id, pane);
        return true;
    }

    private bool CommitCaretCharacter(Guid id, Pane pane, char character)
    {
        if (pane.ChoicePending || pane.Navigating || pane.Popup is not { Visible: true } popup || popup.CommitPlan(character) is not { } plan)
            return false;
        var revision = pane.Editor.WorkspaceRevision;
        var typed = character.ToString();
        return CurrentCaret(pane, revision, pane.LanguageSequence) &&
            ApplyCaretEdits(id, pane, revision, plan.Edits, plan.Caret, plan.Typed == typed ? typed : "", plan.Fields);
    }

    private void ClearHover(Guid id, Pane pane)
    {
        if (pane.Hover is not { } hover) return;
        if (hover.Painted) pane.Editor.HideWorkspaceHover();
        pane.Hover = null;
        Post(new { channel = Channel, kind = "hoverChanged", pane.Page, id,
            revision = pane.DeliveredRevision, ticket = ++pane.HoverTicket, offset = -1 });
    }

    private bool RequestHover(Guid id, Pane pane, bool pointer)
    {
        if (pane.Room is not null || pane.Editor.WorkspaceRevision != pane.DeliveredRevision ||
            pane.Editor.ReadWorkspaceHover(pointer) is not { } target) return false;
        if (pointer && pane.Hover is { } previous && previous.Revision == pane.DeliveredRevision && previous.Target == target)
            return true;
        ClearHover(id, pane);
        var request = new HoverProbe(pane.DeliveredRevision, target);
        pane.Hover = request;
        if (!pointer) request.Painted = pane.Editor.PresentWorkspaceHover(target, "");
        Post(new { channel = Channel, kind = "hoverChanged", pane.Page, id,
            revision = request.Revision, ticket = ++pane.HoverTicket, offset = target.Offset });
        return true;
    }

    private static void ObserveCommandSelection(Pane pane, HickoryEditor.WorkspaceView view)
    {
        if (pane.CommandSelection == (view.Anchor, view.Caret)) return;
        pane.CommandSelection = (view.Anchor, view.Caret);
        pane.PendingSourceCommandTicket = 0;
        pane.SelectionEpoch++;
    }

    private int ApplySelectionCommand(Request request, Pane pane)
    {
        if (pane.Room is not null || !pane.Editor.Visible || request.Revision != pane.DeliveredRevision ||
            request.Sequence <= 0 || pane.PendingSourceCommandTicket != request.Sequence) return -1;
        pane.PendingSourceCommandTicket = 0;
        if (pane.Editor.ReadWorkspaceView() is not { } before || pane.CommandSelection != (before.Anchor, before.Caret) ||
            !pane.Editor.RevealWorkspaceSelection(request.Revision, request.Anchor, request.Caret, null)) return -1;
        if (pane.Editor.ReadWorkspaceView() is { } after) ObserveCommandSelection(pane, after);
        DismissCaret(request.Id, pane);
        QueueCaret(request.Id, pane);
        return pane.SelectionEpoch;
    }

    private bool RequestSourceCommand(Guid id, Pane pane, string command)
    {
        var selection = command is "expandSelection" or "shrinkSelection";
        if (pane.Room is not null || (!selection && pane.Editor.ReadOnly) || !pane.Editor.Visible ||
            pane.Editor.WorkspaceRevision != pane.DeliveredRevision || pane.Editor.ReadWorkspaceView() is not { } view) return false;
        pane.Editor.FocusWorkspaceSource();
        // RichEdit owns the current selection. Column commands need no provider response.
        if (command is "rectangle" or "cursorAbove" or "cursorBelow")
        {
            var accepted = command == "rectangle" ? pane.Editor.SelectSourceRectangle() :
                pane.Editor.AddSourceCursor(command == "cursorAbove" ? -1 : 1);
            if (accepted)
            {
                pane.PendingSourceCommandTicket = 0;
                DismissCaret(id, pane);
                Post(new { channel = Channel, kind = "sourceFocused", pane.Page, id });
            }
            return accepted;
        }
        ObserveCommandSelection(pane, view);
        var guarded = selection || command == "toggleLineComment";
        pane.PendingSourceCommandTicket = guarded ? ++pane.SourceCommandTicket : 0;
        Post(new { channel = Channel, kind = "sourceFocused", pane.Page, id });
        Post(new { channel = Channel, kind = "sourceCommand", pane.Page, id, command,
            revision = pane.DeliveredRevision, view.Anchor, view.Caret, epoch = pane.SelectionEpoch, sequence = pane.PendingSourceCommandTicket });
        return true;
    }

    private bool HandleCaretKey(Guid id, Pane pane, Keys keys)
    {
        if (keys == (Keys.Shift | Keys.F1)) return RequestHover(id, pane, pointer: false);
        ClearHover(id, pane);
        if (keys == Keys.Escape) pane.PendingSourceCommandTicket = 0;
        var sourceCommand = keys switch
        {
            Keys.Control | Keys.I => "expandSelection",
            Keys.Control | Keys.OemQuestion => "toggleLineComment",
            Keys.Alt | Keys.Up => "moveLinesUp",
            Keys.Alt | Keys.Down => "moveLinesDown",
            Keys.Alt | Keys.Shift | Keys.Down => "duplicateLines",
            Keys.Control | Keys.Shift | Keys.K => "deleteLines",
            _ => null,
        };
        if (sourceCommand is not null) return RequestSourceCommand(id, pane, sourceCommand);
        if (keys == (Keys.Control | Keys.OemPeriod))
        {
            if (pane.Editor.ReadOnly || pane.Editor.ReadWorkspaceCaret() is null) return false;
            ReportCaret(id, pane, "quickFix");
            return true;
        }
        if (keys == (Keys.Control | Keys.Alt | Keys.Left) || keys == (Keys.Control | Keys.Alt | Keys.Right))
        {
            if (pane.Editor.ReadWorkspaceView() is null) return false;
            Post(new { channel = Channel, kind = "historyRequested", pane.Page, id,
                direction = (keys & Keys.KeyCode) == Keys.Left ? -1 : 1 });
            return true;
        }
        if (keys == Keys.F12 || keys == (Keys.Shift | Keys.F12) || keys == (Keys.Control | Keys.F12))
        {
            if (pane.Editor.ReadWorkspaceCaret() is null) return false;
            var query = keys == (Keys.Shift | Keys.F12) ? "references"
                : keys == (Keys.Control | Keys.F12) ? "outline" : "definition";
            ReportCaret(id, pane, "navigation:" + query);
            return true;
        }
        if (keys == (Keys.Control | Keys.Alt | Keys.Down) || keys == (Keys.Control | Keys.Alt | Keys.Up))
        {
            if (!pane.Editor.MoveToWorkspaceOccurrence((keys & Keys.KeyCode) == Keys.Down)) return false;
            DismissCaret(id, pane);
            QueueCaret(id, pane);
            return true;
        }
        if (keys == (Keys.Control | Keys.Space))
        {
            if (pane.Editor.ReadOnly || pane.Editor.ReadWorkspaceCaret(includeLinked: true) is null) return false;
            ReportCaret(id, pane, "explicit");
            return true;
        }
        if (keys == Keys.Escape && (pane.OfferRequested || !pane.LanguageLinked && pane.Popup?.Visible == true))
        {
            DismissCaret(id, pane);
            QueueCaret(id, pane);
            return true;
        }
        if (pane.Popup is { Visible: true } popup && popup.Contains(popup.Index) &&
            CurrentCaret(pane, pane.Editor.WorkspaceRevision, pane.LanguageSequence, pane.OfferRequested))
        {
            if (keys is Keys.Up or Keys.Down)
            {
                popup.MoveSelection(keys == Keys.Down ? 1 : -1);
                PlaceCaretPopup(pane);
                Post(new { channel = Channel, kind = "completionSelected", pane.Page, id,
                    revision = pane.Editor.WorkspaceRevision, sequence = pane.LanguageSequence, index = popup.Index });
                return true;
            }
            if (keys is Keys.Tab or Keys.Enter)
            {
                ChooseCaretRow(id, pane, popup.Index, insert: keys == Keys.Enter);
                return true;
            }
        }
        if ((keys & Keys.KeyCode) is Keys.Left or Keys.Right or Keys.Up or Keys.Down or Keys.Home or Keys.End or Keys.PageUp or Keys.PageDown)
        {
            DismissCaret(id, pane);
            QueueCaret(id, pane);
        }
        return false;
    }

    private async Task RunRoom(Request message, Pane pane)
    {
        using var lifetime = pane.Room!;
        var endpoint = new UriBuilder(core.Source);
        endpoint.Scheme = endpoint.Scheme == "https" ? "wss" : "ws";
        endpoint.Path = "/api/ws";
        endpoint.Fragment = "";
        endpoint.Query = "doc=" + Uri.EscapeDataString("doc:" + message.Document);
        void State(string state)
        {
            if (!lifetime.IsCancellationRequested) Post(new { channel = Channel, kind = "roomState", message.Page, message.Id, state });
        }
        async Task<bool> Authorize(CancellationToken token)
        {
            var reply = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            pane.PendingAdmission = reply;
            Post(new { channel = Channel, kind = "roomAdmission", message.Page, message.Id, admission = ++pane.AdmissionTicket });
            try { return await reply.Task.WaitAsync(token); }
            finally { pane.PendingAdmission = null; }
        }
        try
        {
            await pane.Editor.RunReplicaRoomAsync(endpoint.Uri, status => State(status switch
            {
                ReplicaRoomState.Synced => "synced", ReplicaRoomState.Connecting => "connecting",
                ReplicaRoomState.Offline => "offline", _ => "failed",
            }), lifetime.Token, Authorize);
        }
        catch (Exception error) when (error is InvalidDataException or InvalidOperationException or WebSocketException or EntryPointNotFoundException)
        { State("failed"); }
        finally { pane.Room = null; }
    }

    private static void Close(Pane pane)
    {
        pane.Room?.Cancel();
        pane.Editor.Dispose();
    }

    private Rectangle PixelBounds(Request message)
    {
        if (!double.IsFinite(message.Scale) || message.Scale is < 0.25 or > 8) return Rectangle.Empty;
        int Pixel(double value, int limit) => (int)Math.Clamp(Math.Round(value * message.Scale), 0, limit);
        var size = view.ClientSize;
        var left = Pixel(message.X, size.Width);
        var top = Pixel(message.Y, size.Height);
        var right = Pixel((double)message.X + message.Width, size.Width);
        var bottom = Pixel((double)message.Y + message.Height, size.Height);
        return Rectangle.FromLTRB(left, top, right, bottom);
    }

    private void Place(HickoryEditor editor, Request message)
    {
        var bounds = PixelBounds(message);
        editor.Visible = bounds.Width > 0 && bounds.Height > 0;
        if (!editor.Visible) return;
        bounds.Offset(view.Location);
        editor.Bounds = bounds;
        editor.BringToFront();
    }

    private void UpdateOcclusion(Pane pane)
    {
        var occlusion = pane.Occlusion;
        var editor = pane.Editor;
        var previous = editor.Region;
        if (occlusion.Width <= 0 || occlusion.Height <= 0)
            editor.Region = null;
        else
        {
            occlusion.Offset(view.Left - editor.Left, view.Top - editor.Top);
            var visible = new Region(editor.ClientRectangle);
            visible.Exclude(occlusion);
            editor.Region = visible;
        }
        previous?.Dispose();
    }

    public bool SaveFocusedPane(Keys keys)
    {
        if (keys != (Keys.Control | Keys.S)) return false;
        foreach (var (id, pane) in panes)
        {
            if (!pane.Editor.ContainsFocus) continue;
            pane.Editor.QueueWorkspaceSave(() =>
            {
                if (panes.TryGetValue(id, out var current) && current == pane)
                    Post(new { channel = Channel, kind = "save", pane.Page, id });
            });
            return true;
        }
        return false;
    }

    public void Clear()
    {
        editorPalette = default;
        proseFont = default;
        pendingOpens.Clear();
        foreach (var pane in panes.Values) Close(pane);
        panes.Clear();
    }

    private void Reply(Request request, bool accepted) =>
        Post(new { channel = Channel, kind = "reply", request.Page, request.Ticket, accepted });

    private void ReplyMinimapDensity(Request request, HickoryEditor.MinimapDensity? density) =>
        Post(new { channel = Channel, kind = "minimapDensity", request.Page, request.Ticket, density });

    private void ReplySelectionCommand(Request request, int epoch) =>
        Post(new { channel = Channel, kind = "selectionCommandReply", request.Page, request.Ticket, epoch });

    private void Post(object message)
    {
        if (!owner.IsDisposed && !view.IsDisposed && isWorkspacePage(core.Source))
            core.PostWebMessageAsJson(JsonSerializer.Serialize(message, Json));
    }

    public const string Script = """
        (() => {
          if (window.top !== window || location.pathname !== '/simple.html' || !window.chrome?.webview) return;
          const transport = window.chrome.webview;
          const channel = 'hickory-source';
          const page = crypto.randomUUID();
          let ticket = 0;
          const replies = new Map();
          function signal() {
            const listeners = new Set();
            return { connect: listener => listeners.add(listener), disconnect: listener => listeners.delete(listener),
              emit: (...args) => listeners.forEach(listener => listener(...args)) };
          }
          const sourceEdited = signal(), sourceBatchEdited = signal(), sourceViewChanged = signal(), historyRequested = signal(), saveRequested = signal(),
            sourceCommandRequested = signal(), sourceFocused = signal(), fileReferenceRequested = signal(),
            caretLanguageChanged = signal(), caretCompletionSelected = signal(), caretCompletionChosen = signal(),
            sourceHoverChanged = signal(),
            roomEdited = signal(), roomAdmission = signal(), roomState = signal();
          transport.addEventListener('message', ({data}) => {
            if (data?.channel !== channel || data.page !== page) return;
            if (data.kind === 'edit') sourceEdited.emit(data.id, data.baseRevision, data.start, data.end, data.text);
            if (data.kind === 'batchEdit') sourceBatchEdited.emit(data.id, data.baseRevision, data.edits, data.caret);
            if (data.kind === 'sourceView') sourceViewChanged.emit(data.id, data.revision, data.view);
            if (data.kind === 'sourceFocused') sourceFocused.emit(data.id);
            if (data.kind === 'historyRequested') historyRequested.emit(data.id, data.direction);
            if (data.kind === 'fileReferenceRequested') fileReferenceRequested.emit(data.id, data.revision, data.offset);
            if (data.kind === 'sourceCommand') sourceCommandRequested.emit(data.id, data.revision, data.anchor, data.caret, data.command, data.epoch, data.sequence);
            if (data.kind === 'caretLanguage') caretLanguageChanged.emit(data.id, data.revision, data.sequence, data.caret, data.reason, data.typed);
            if (data.kind === 'hoverChanged') sourceHoverChanged.emit(data.id, data.revision, data.ticket, data.offset);
            if (data.kind === 'completionSelected') caretCompletionSelected.emit(data.id, data.revision, data.sequence, data.index);
            if (data.kind === 'completionChosen') caretCompletionChosen.emit(data.id, data.revision, data.sequence, data.index, data.insert);
            if (data.kind === 'save') saveRequested.emit(data.id);
            if (data.kind === 'roomEdit') roomEdited.emit(data.id, data.revision, data.edits);
            if (data.kind === 'roomAdmission') roomAdmission.emit(data.id, data.admission);
            if (data.kind === 'roomState') roomState.emit(data.id, data.state);
            if (data.kind === 'reply') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.accepted === true);
            }
            if (data.kind === 'minimapDensity') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.density);
            }
            if (data.kind === 'selectionCommandReply') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.epoch);
            }
          });
          function send(operation, id, fields = {}, done) {
            const next = ++ticket;
            if (done) replies.set(next, done);
            try { transport.postMessage({ channel, page, operation, id, ticket: next, ...fields }); }
            catch {
              replies.delete(next);
              done?.(false);
            }
          }
          window.hickoryWinFormsSource = Promise.resolve({ sourceEdited, sourceBatchEdited, sourceViewChanged, historyRequested, saveRequested, roomEdited, roomAdmission, roomState,
            sourceCommandRequested, sourceFocused, fileReferenceRequested,
            caretLanguageChanged, caretCompletionSelected, caretCompletionChosen, sourceHoverChanged,
            collaboration: __HICKORY_ROOM__,
            setMarkdownProseFont: text => send('proseFont', page, {text}),
            setEditorPalette: (text, dark) => send('palette', page, {text, allow: dark}),
            setEditorPaletteWithSemantic: (text, dark, colors) => send('palette', page, {text, allow: dark, colors}),
            openPane: (id, text, caret, readOnly, markdown, done) => send('open', id, {text, caret, readOnly, markdown}, done),
            openRoomPane: (id, document, text, caret, done) => send('openRoom', id, {document, text, caret, markdown: true}, done),
            decideRoomAdmission: (id, admission, allow) => send('admitRoom', id, {admission, allow}),
            replacePane: (id, revision, text, caret, done) => send('replace', id, {revision, text, caret}, done),
            placePane: (id, x, y, width, height) => send('place', id, {x, y, width, height, scale: devicePixelRatio}),
            occludePane: (id, x, y, width, height) => send('occlude', id, {x, y, width, height, scale: devicePixelRatio}),
            readMinimapDensity: (id, revision, samples, done) => send('minimapDensity', id, {revision, width: samples}, done),
            scrollMinimap: (id, revision, line, end) => send('scrollMinimap', id, {revision, caret: line, allow: end}),
            revealPane: (id, revision, anchor, caret, text, done) => send('reveal', id, {revision, anchor, caret, text}, done),
            applyReviewedDraft: (id, revision, anchor, caret, text, done) => send('applyReviewedDraft', id, {revision, anchor, caret, text}, done),
            applyReviewedDraftGroup: (text, done) => send('applyReviewedDraftGroup', page, {text}, done),
            setReadOnly: (id, readOnly) => send('readOnly', id, {readOnly}),
            setSourcePairPath: (id, text) => send('sourcePairPath', id, {text}),
            presentAuthorship: (id, revision, ranges) => send('authorship', id, {revision, ranges}),
            presentSemanticColors: (id, revision, ranges) => send('semanticColors', id, {revision, ranges}),
            presentInlayHints: (id, revision, hints) => send('inlayHints', id, {revision, hints}),
            presentFileReferences: (id, revision, ranges) => send('fileReferences', id, {revision, ranges}),
            presentDiagnostics: (id, revision, diagnostics) => send('diagnostics', id, {revision, diagnostics}),
            openFind: id => send('find', id),
            requestSourceCommand: (id, query) => send('requestSourceCommand', id, {query}),
            applySelectionCommand: (id, revision, sequence, anchor, caret, done) => send('applySelectionCommand', id, {revision, sequence, anchor, caret}, done),
            requestCaretCompletion: id => send('requestCompletion', id),
            requestCaretNavigation: (id, query, text) => send('requestNavigation', id, {query, text}),
            presentCaretLanguage: (id, revision, sequence, text) => send('caretLanguage', id, {revision, sequence, text}),
            presentSourceHover: (id, revision, sequence, text) => send('sourceHover', id, {revision, sequence, text}),
            applyCaretCompletion: (id, revision, sequence, text, caret, done) => send('applyCompletion', id, {revision, sequence, text, caret}, done),
            closePane: id => send('close', id)
          });
        })();
        """;
}
#endif
