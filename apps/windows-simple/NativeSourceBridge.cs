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
    private (Guid Page, bool Studio, bool Dark) editorPalette;
    private readonly bool collaboration = Environment.GetEnvironmentVariable("HICKORY_RUST_ROOM") == "1";

    private sealed class Pane(Guid page, HickoryEditor editor)
    {
        public Guid Page { get; } = page;
        public HickoryEditor Editor { get; } = editor;
        public CancellationTokenSource? Room { get; set; }
        public TaskCompletionSource<bool>? PendingAdmission { get; set; }
        public int AdmissionTicket { get; set; }
        public int Revision { get; set; }
    }

    private sealed record Request(string Channel, string Operation, Guid Page, Guid Id, int Ticket,
        string? Text, long Revision, long Caret, bool ReadOnly, bool Markdown,
        int X, int Y, int Width, int Height, double Scale, string? Document, int Admission, bool Allow,
        long[][]? Ranges);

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
        if (message.Operation == "palette" && message.Text is ("classic" or "studio"))
        {
            editorPalette = (message.Page, message.Text == "studio", message.Allow);
            foreach (var current in panes.Values)
                if (current.Page == message.Page) ApplyEditorPalette(current.Editor, current.Page);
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
            if (message.Operation == "replace") Reply(message, false);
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
                Reply(message, message.Text is { } source &&
                    pane.Editor.SynchronizeWorkspaceSource(message.Revision, source, message.Caret));
                break;
            case "place":
                Place(pane.Editor, message);
                break;
            case "readOnly":
                if (pane.Room is null) pane.Editor.ReadOnly = message.ReadOnly;
                break;
            case "authorship":
                var revision = pane.Room is null ? pane.Editor.WorkspaceRevision : pane.Revision;
                if (message.Revision == revision && message.Ranges is { } ranges)
                    pane.Editor.PresentAuthorship(ranges);
                break;
            case "find":
                if (pane.Editor.Visible) pane.Editor.OpenFind();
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
            Color.FromArgb(foreground | unchecked((int)0xff000000)));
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
        if (!live)
            editor.WorkspaceSourceEdited += edit =>
            {
                if (edit.Batch is { } edits)
                    Post(new { channel = Channel, kind = "batchEdit", message.Page, message.Id, edit.BaseRevision, edits, edit.Caret });
                else
                    Post(new { channel = Channel, kind = "edit", message.Page, message.Id,
                        edit.BaseRevision, edit.Start, edit.End, edit.Text });
            };
        var wrapping = Environment.GetEnvironmentVariable("HICKORY_RUST_WRAP");
        if (wrapping == "code") editor.SetSoftWrap(SoftWrap.Code);
        if (wrapping == "prose") editor.SetSoftWrap(SoftWrap.Prose);
        if (message.Markdown) editor.ConfigureMarkdownPreviews(true, KatexEquationPreview.CreateFactory(),
            KatexEquationPreview.CreateFactory(inline: true));
        if (live)
        {
            _ = editor.Handle;
            pane.Room = new CancellationTokenSource();
            editor.ReplicaSourceEdited += edits => Post(new { channel = Channel, kind = "roomEdit", message.Page, message.Id,
                revision = pane.Revision++, edits });
            _ = RunRoom(message, pane);
        }
        return true;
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

    private void Place(HickoryEditor editor, Request message)
    {
        if (!double.IsFinite(message.Scale) || message.Scale is < 0.25 or > 8) return;
        int Pixel(double value, int limit) => (int)Math.Clamp(Math.Round(value * message.Scale), 0, limit);
        var size = view.ClientSize;
        var left = Pixel(message.X, size.Width);
        var top = Pixel(message.Y, size.Height);
        var right = Pixel((double)message.X + message.Width, size.Width);
        var bottom = Pixel((double)message.Y + message.Height, size.Height);
        editor.Visible = right > left && bottom > top;
        if (!editor.Visible) return;
        editor.Bounds = new Rectangle(view.Left + left, view.Top + top, right - left, bottom - top);
        editor.BringToFront();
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
        pendingOpens.Clear();
        foreach (var pane in panes.Values) Close(pane);
        panes.Clear();
    }

    private void Reply(Request request, bool accepted) =>
        Post(new { channel = Channel, kind = "reply", request.Page, request.Ticket, accepted });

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
          const sourceEdited = signal(), sourceBatchEdited = signal(), saveRequested = signal(),
            roomEdited = signal(), roomAdmission = signal(), roomState = signal();
          transport.addEventListener('message', ({data}) => {
            if (data?.channel !== channel || data.page !== page) return;
            if (data.kind === 'edit') sourceEdited.emit(data.id, data.baseRevision, data.start, data.end, data.text);
            if (data.kind === 'batchEdit') sourceBatchEdited.emit(data.id, data.baseRevision, data.edits, data.caret);
            if (data.kind === 'save') saveRequested.emit(data.id);
            if (data.kind === 'roomEdit') roomEdited.emit(data.id, data.revision, data.edits);
            if (data.kind === 'roomAdmission') roomAdmission.emit(data.id, data.admission);
            if (data.kind === 'roomState') roomState.emit(data.id, data.state);
            if (data.kind === 'reply') {
              const callback = replies.get(data.ticket);
              replies.delete(data.ticket);
              callback?.(data.accepted === true);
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
          window.hickoryWinFormsSource = Promise.resolve({ sourceEdited, sourceBatchEdited, saveRequested, roomEdited, roomAdmission, roomState,
            collaboration: __HICKORY_ROOM__,
            setEditorPalette: (text, dark) => send('palette', page, {text, allow: dark}),
            openPane: (id, text, caret, readOnly, markdown, done) => send('open', id, {text, caret, readOnly, markdown}, done),
            openRoomPane: (id, document, text, caret, done) => send('openRoom', id, {document, text, caret, markdown: true}, done),
            decideRoomAdmission: (id, admission, allow) => send('admitRoom', id, {admission, allow}),
            replacePane: (id, revision, text, caret, done) => send('replace', id, {revision, text, caret}, done),
            placePane: (id, x, y, width, height) => send('place', id, {x, y, width, height, scale: devicePixelRatio}),
            setReadOnly: (id, readOnly) => send('readOnly', id, {readOnly}),
            presentAuthorship: (id, revision, ranges) => send('authorship', id, {revision, ranges}),
            openFind: id => send('find', id),
            closePane: id => send('close', id)
          });
        })();
        """;
}
#endif
