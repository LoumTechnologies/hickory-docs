<winhost:doc xmlns:winhost="http://www.hickorydocs.com/1.0">
# Embed the Rust editor in WinForms

For maintainers mounting a source editor in a .NET Windows application.
Rust owns the source. A native RichTextBox receives the current window
and handles typing, the visible selection and shaping. A document-wide
scroll bar is indexed using the Rust source line count.

## Keep source snapshots outside the control

Use the same UTF-16 coordinate system as Windows. Rust creates a retained
snapshot for every source window. Only a valid snapshot from the same
buffer can be passed for an edit. Strict UTF-8 encoding protects the source
when a reported edit contains an unpaired surrogate.

An optional replica owns the same snapshots and records only local Yrs
transactions for Undo and Redo. The host sends its update packets to peers.
Keep the ordinary buffer constructor usable with a library built without
collaboration.

When saved bytes are already available, keep them in a separate readable
snapshot while the room fills the replica. Compare the exact Rust snapshots
at admission so equal-looking Unicode or different line endings cannot
silently replace the preview. Existing view snapshots remain readable after
the handoff.

<winhost:copy id="editor-windows-snapshot">
using System.Buffers.Binary;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using Microsoft.Win32.SafeHandles;

namespace Hickory.Editor;

public sealed record ReplicaSourceEdit(long Start, long End, string Text);
public readonly record struct WorkspaceLinkedField(long From, long To, long Index, long Id = 0, long Parent = 0,
    JsonElement? Transform = null, bool ScopeExit = false)
{
    internal bool Editable => !ScopeExit && (Transform is null || Transform.Value.ValueKind == JsonValueKind.Null);
}

public sealed record WorkspaceLinkedCompletion(long Anchor, long Active, JsonElement Scopes);

internal readonly record struct SourceSpan(long Start, long End);

internal sealed record LinkedState(WorkspaceLinkedField[] Fields, long Active, JsonElement? Scopes = null)
{
    internal const int Limit = 4096;

    internal bool Contains(SourceSpan range) => Fields.Any(field =>
        field.Editable && field.Index == Active && field.From <= range.Start && range.End <= field.To);

    internal static readonly JsonSerializerOptions PlanJson = new() { PropertyNamingPolicy = JsonNamingPolicy.CamelCase };
    private static readonly JsonElement EmptyScopes = JsonSerializer.SerializeToElement(Array.Empty<int>());
    internal byte[] Metadata(long anchor) => JsonSerializer.SerializeToUtf8Bytes(
        new { anchor, Fields, Active, Scopes = Scopes ?? EmptyScopes }, PlanJson);

    internal byte[]? Programs() => Fields.All(field => field.Editable) ? null : JsonSerializer.SerializeToUtf8Bytes(Fields, PlanJson);

    internal NativeLinkedField[] NativeFields() => Fields.Select((field, ordinal) => new NativeLinkedField
    {
        From = (nuint)field.From, To = (nuint)field.To, Index = (nuint)field.Index,
        Id = (nuint)(field.Id == 0 ? ordinal + 1 : field.Id), Parent = (nuint)field.Parent,
    }).ToArray();
}

internal sealed class EditorBuffer : IDisposable
{
    private static readonly UTF8Encoding Utf8 = new(false, true);
    private readonly BufferHandle? handle;
    private readonly ReplicaHandle? replica;
    private BufferHandle? savedPreview;
    internal uint ClientId { get; }
    internal bool IsReplica => replica is not null;
    internal bool HasSavedPreview => savedPreview is not null;

    internal EditorBuffer(byte[] utf8)
    {
        handle = OpenSource(utf8);
    }

    private static BufferHandle OpenSource(byte[] utf8)
    {
        var opened = Native.hick_editor_open(utf8, (nuint)utf8.Length);
        if (!opened.IsInvalid) return opened;
        opened.Dispose();
        throw new ArgumentException("The editor requires valid UTF-8 source.", nameof(utf8));
    }

    internal EditorBuffer(uint clientId, byte[]? savedUtf8 = null)
    {
        ClientId = clientId;
        try { replica = Native.hick_editor_replica_open_with_history(clientId); }
        catch (EntryPointNotFoundException error)
        {
            throw new NotSupportedException("Build the Rust editor with the collaboration feature.", error);
        }
        try
        {
            if (replica.IsInvalid) throw new InvalidOperationException("The editor could not open a replica.");
            if (savedUtf8 is not null) savedPreview = OpenSource(savedUtf8);
        }
        catch
        {
            replica.Dispose();
            throw;
        }
    }

    internal Snapshot Capture()
    {
        var captured = savedPreview is { } preview ? Native.hick_editor_snapshot(preview)
            : replica is null ? Native.hick_editor_snapshot(handle!) : Native.hick_editor_replica_snapshot(replica);
        if (!captured.IsInvalid) return new Snapshot(this, captured);
        captured.Dispose();
        throw new InvalidOperationException("The editor could not retain a source snapshot.");
    }

    internal bool AdmitSavedPreview()
    {
        if (savedPreview is not { } preview) return true;
        using var shown = Native.hick_editor_snapshot(preview);
        using var live = Native.hick_editor_replica_snapshot(replica!);
        if (shown.IsInvalid || live.IsInvalid || !Native.hick_editor_snapshot_equal(shown, live)) return false;
        savedPreview = null;
        preview.Dispose();
        return true;
    }

    internal bool Replace(Snapshot source, SourceSpan before, string text) => Replace(source, before, text, out _);

    internal bool Replace(Snapshot source, SourceSpan before, string text, out byte[]? update)
    {
        update = null;
        if (HasSavedPreview || !source.BelongsTo(this) || before.Start < 0 || before.End < before.Start) return false;
        byte[] bytes;
        try { bytes = Utf8.GetBytes(text); }
        catch (EncoderFallbackException) { return false; }

        if (replica is not null)
        {
            update = CopyBlob(Native.hick_editor_replica_replace(replica, source.Handle, (nuint)before.Start,
                (nuint)before.End, bytes, (nuint)bytes.Length));
            return update is not null;
        }
        return Native.hick_editor_replace(handle!, source.Handle, (nuint)before.Start,
            (nuint)before.End, bytes, (nuint)bytes.Length) == 0;
    }

    internal bool ReplaceMany(Snapshot source, IReadOnlyList<ReplicaSourceEdit> edits, out byte[]? update, LinkedState? linked = null)
    {
        update = null;
        if (PackReplacements(source, edits) is not { } packed) return false;
        var (input, length) = packed;
        var count = (nuint)edits.Count;
        if (linked is not null && !source.ValidateLinkedFields(linked, input, length, count)) return false;
        if (replica is null)
            return Native.hick_editor_replace_utf16_many(handle!, source.Handle, input, length, count) == 0;
        update = CopyBlob(Native.hick_editor_replica_replace_utf16_many(replica, source.Handle, input, length, count));
        return update is not null;
    }

    internal Snapshot? PrepareDraft(Snapshot source, IReadOnlyList<ReplicaSourceEdit> edits)
    {
        if (replica is not null || PackReplacements(source, edits) is not { } packed) return null;
        var draft = Native.hick_editor_preview_replace_utf16_many(source.Handle, packed.Input, packed.Length, (nuint)edits.Count);
        if (!draft.IsInvalid) return new Snapshot(this, draft);
        draft.Dispose();
        return null;
    }

    internal void PublishDraft(Snapshot source, Snapshot draft)
    {
        if (Native.hick_editor_restore(handle!, source.Handle, draft.Handle) != 0)
            throw new InvalidOperationException("A prepared draft lost its native source revision.");
    }

    private (byte[] Input, nuint Length)? PackReplacements(Snapshot source, IReadOnlyList<ReplicaSourceEdit> edits)
    {
        if (HasSavedPreview || !source.BelongsTo(this) || edits.Count == 0 || edits.Count > Snapshot.MatchLimit)
            return null;
        using var packed = new MemoryStream();
        var tableLength = edits.Count * 16;
        packed.SetLength(tableLength);
        packed.Position = tableLength;
        var payloads = new Dictionary<string, (uint At, uint Length)>(StringComparer.Ordinal);
        try
        {
            for (var index = 0; index < edits.Count; index++)
            {
                var edit = edits[index];
                if (edit.Start < 0 || edit.End < edit.Start || edit.End > uint.MaxValue) return null;
                if (!payloads.TryGetValue(edit.Text, out var payload))
                {
                    var bytes = Utf8.GetBytes(edit.Text);
                    if (packed.Length + bytes.Length > Array.MaxLength) return null;
                    payload = ((uint)(packed.Position - tableLength), (uint)bytes.Length);
                    packed.Write(bytes);
                    payloads.Add(edit.Text, payload);
                }
                var record = packed.GetBuffer().AsSpan(index * 16, 16);
                BinaryPrimitives.WriteUInt32LittleEndian(record, (uint)edit.Start);
                BinaryPrimitives.WriteUInt32LittleEndian(record[4..], (uint)edit.End);
                BinaryPrimitives.WriteUInt32LittleEndian(record[8..], payload.At);
                BinaryPrimitives.WriteUInt32LittleEndian(record[12..], payload.Length);
            }
        }
        catch (EncoderFallbackException) { return null; }
        return (packed.GetBuffer(), (nuint)packed.Length);
    }

    internal static bool IsLiteralMarkdownCell(string text)
    {
        try
        {
            var bytes = Utf8.GetBytes(text);
            return Native.hick_editor_markdown_cell_is_literal(bytes, (nuint)bytes.Length);
        }
        catch (EncoderFallbackException) { return false; }
        catch (EntryPointNotFoundException) { return false; }
    }

    internal bool ReplaceMarkdownCell(Snapshot source, MarkdownCell cell, string replacement) =>
        ReplaceMarkdownCell(source, cell, replacement, out _);

    internal bool ReplaceMarkdownCell(Snapshot source, MarkdownCell cell, string replacement, out byte[]? update)
    {
        update = null;
        return source.BelongsTo(this) && cell.Span is { } span && source.Read(span) == cell.Text &&
            IsLiteralMarkdownCell(replacement) && Replace(source, span, replacement, out update);
    }

    internal byte[]? StateVector() => replica is null ? null : CopyBlob(Native.hick_editor_replica_vector(replica));
    internal byte[]? UpdateSince(byte[] vector) => replica is null ? null :
        CopyBlob(Native.hick_editor_replica_diff(replica, vector, (nuint)vector.Length));

    internal int Merge(byte[] update, List<ReplicaSourceEdit>? edits = null) => replica is null ? -1 : edits is null
        ? Native.hick_editor_replica_apply(replica, update, (nuint)update.Length)
        : Native.hick_editor_replica_apply_observed(replica, update, (nuint)update.Length, 0, Observe(edits));

    internal bool CanReplay(bool undo) => !HasSavedPreview && replica is not null &&
        Native.hick_editor_replica_can_replay_history(replica, undo);
    internal byte[]? Replay(bool undo, List<ReplicaSourceEdit>? edits = null) => HasSavedPreview || replica is null ? null :
        CopyBlob(edits is null ? Native.hick_editor_replica_replay_history(replica, undo)
            : Native.hick_editor_replica_replay_history_observed(replica, undo, 0, Observe(edits)));

    private static Native.ReplicaObserver Observe(List<ReplicaSourceEdit> edits) => (_, range, text, length) =>
        edits.Add(new ReplicaSourceEdit(checked((long)range.Start), checked((long)range.End),
            Marshal.PtrToStringUTF8(text, checked((int)length)) ?? ""));

    internal byte[]? Anchor(Snapshot source, long offset, bool right) =>
        replica is null || !source.BelongsTo(this) || offset < 0 ? null :
        CopyBlob(Native.hick_editor_replica_anchor(replica, source.Handle, (nuint)offset, right));

    internal long? Resolve(byte[]? anchor) => replica is not null && anchor is not null &&
        Native.hick_editor_replica_resolve(replica, anchor, (nuint)anchor.Length, out var offset) == 0
        ? checked((long)offset) : null;

    private static byte[]? CopyBlob(BlobHandle blob)
    {
        using (blob)
        {
            if (blob.IsInvalid) return null;
            var length = checked((int)Native.hick_editor_blob_len(blob));
            if (length == 0) return [];
            var bytes = new byte[length];
            Marshal.Copy(Native.hick_editor_blob_data(blob), bytes, 0, length);
            return bytes;
        }
    }

    public void Dispose()
    {
        savedPreview?.Dispose();
        handle?.Dispose();
        replica?.Dispose();
    }

    internal sealed class Snapshot(EditorBuffer owner, SnapshotHandle handle) : IDisposable
    {
        internal const int MatchLimit = 10_000;
        internal SnapshotHandle Handle { get; } = handle;
        internal long Length => checked((long)Native.hick_editor_utf16_length(Handle));
        internal long Lines => checked((long)Native.hick_editor_line_count(Handle));
        internal bool BelongsTo(EditorBuffer document) => owner == document && !Handle.IsClosed;

        internal NativeSourcePairPlan? PlanSourcePair(byte[] path, WindowSelection selection, char key, NativeSourcePair? known)
        {
            var anchor = (nuint)selection.Start;
            var caret = (nuint)selection.End;
            var length = (nuint)path.Length;
            var result = known is { } pair
                ? Native.hick_editor_plan_source_pair(Handle, path, length, anchor, caret, key, in pair, out var plan)
                : Native.hick_editor_plan_source_pair(Handle, path, length, anchor, caret, key, 0, out plan);
            return result == 0 ? plan : null;
        }

        internal bool ValidateLinkedFields(LinkedState linked, byte[]? packed = null, nuint length = 0, nuint count = 0)
        {
            if (linked.Programs() is { } programs)
                return Native.hick_editor_validate_transformed_fields(Handle, packed, length, count, programs, (nuint)programs.Length);
            var fields = linked.NativeFields();
            return Native.hick_editor_validate_linked_fields_v2(Handle, packed, length, count, fields, (nuint)fields.Length);
        }

        internal (LinkedState Next, ReplicaSourceEdit[] Edits, WindowSelection Selection)? PlanLinkedEdit(
            LinkedState linked, SourceSpan range, string text)
        {
            byte[] utf8;
            try { utf8 = Utf8.GetBytes(text); }
            catch (EncoderFallbackException) { return null; }
            var bounds = new NativeRange { Start = (nuint)range.Start, End = (nuint)range.End };
            if (linked.Programs() is { } programs) return PlanTransformedEdit(linked, bounds, utf8, programs);
            var fields = linked.NativeFields();
            var next = new NativeLinkedField[fields.Length];
            var edits = new NativeLinkedReplacement[fields.Length];
            var count = Native.hick_editor_plan_linked_edit_v2(Handle, fields, (nuint)fields.Length, (nuint)linked.Active,
                bounds, utf8, (nuint)utf8.Length, next, out var retained, edits, out var caret);
            if (count == 0 || count > (nuint)fields.Length || retained > (nuint)fields.Length) return null;
            var replacements = new ReplicaSourceEdit[(int)count];
            for (var index = 0; index < replacements.Length; index++)
            {
                var edit = edits[index];
                var inserted = edit.Copies == 1 ? text : string.Concat(Enumerable.Repeat(text, (int)edit.Copies));
                replacements[index] = new((long)edit.From, (long)edit.To, inserted);
            }
            var updated = next.Take((int)retained).Select(field => new WorkspaceLinkedField(
                (long)field.From, (long)field.To, (long)field.Index, (long)field.Id, (long)field.Parent)).ToArray();
            return (linked with { Fields = updated }, replacements, new WindowSelection((long)caret, (long)caret));
        }

        private sealed record TransformedReplacement(long From, long To, string Text);
        private sealed record TransformedEdit(WorkspaceLinkedField[] Fields, TransformedReplacement[] Edits, long Caret);

        private (LinkedState Next, ReplicaSourceEdit[] Edits, WindowSelection Selection)? PlanTransformedEdit(
            LinkedState linked, NativeRange range, byte[] text, byte[] programs)
        {
            var plan = Native.hick_editor_plan_transformed_edit(Handle, programs, (nuint)programs.Length,
                (nuint)linked.Active, range, text, (nuint)text.Length);
            var result = ReadLinkedPlan<TransformedEdit>(plan);
            if (result is null) return null;
            return (linked with { Fields = result.Fields },
                result.Edits.Select(edit => new ReplicaSourceEdit(edit.From, edit.To, edit.Text)).ToArray(),
                new WindowSelection(result.Caret, result.Caret));
        }

        private sealed record ScopeStep(WorkspaceLinkedField[] Fields, long Active, JsonElement Scopes, long Anchor, long Caret);

        internal static bool ValidateScope(LinkedState state, WindowSelection selection)
        {
            var bytes = state.Metadata(selection.Start);
            var range = new NativeRange { Start = (nuint)selection.Start, End = (nuint)selection.End };
            var result = Native.hick_editor_validate_linked_scope(0, bytes, (nuint)bytes.Length, range, 0);
            if (result == 0) return false;
            Native.hick_editor_transformed_edit_release(result);
            return true;
        }

        internal (LinkedState State, WindowSelection Selection)? StepLinkedScope(LinkedState state,
            WindowSelection selection, bool backward)
        {
            var bytes = state.Metadata(selection.Start);
            var range = new NativeRange { Start = (nuint)selection.Start, End = (nuint)selection.End };
            var result = ReadLinkedPlan<ScopeStep>(Native.hick_editor_step_linked_fields(Handle, bytes, (nuint)bytes.Length,
                range, backward ? -1 : 1));
            return result is null ? null : (new LinkedState(result.Fields, result.Active, result.Scopes),
                new WindowSelection(result.Anchor, result.Caret));
        }

        private static T? ReadLinkedPlan<T>(nint plan) where T : class
        {
            if (plan == 0) return null;
            try
            {
                var data = Native.hick_editor_transformed_edit_json(plan, out var length);
                if (data == 0 || Marshal.PtrToStringUTF8(data, checked((int)length)) is not { } json) return null;
                return JsonSerializer.Deserialize<T>(json, LinkedState.PlanJson);
            }
            catch (JsonException) { return null; }
            finally { Native.hick_editor_transformed_edit_release(plan); }
        }

        internal CodeWrapHandle? IndexCode()
        {
            try
            {
                var index = Native.hick_editor_code_wrap_index_snapshot(Handle, 0, (nuint)Length);
                if (!index.IsInvalid) return index;
                index.Dispose();
            }
            catch (EntryPointNotFoundException) { }
            return null;
        }

        internal MarkdownBlock[] ReadMarkdownBlocks(bool includeInline = false)
        {
            using var index = includeInline ? Native.hick_editor_markdown_rich(Handle) : Native.hick_editor_markdown_blocks(Handle);
            return DecodeMarkdown(index);
        }

        internal MarkdownBlock[] ReadMarkdownOpening(bool includeEquations, bool includeInline)
        {
            using var index = Native.hick_editor_markdown_opening(Handle, includeEquations, includeInline);
            return DecodeMarkdown(index);
        }

        internal SourceSpan[] ReadMarkdownLiterals()
        {
            using var index = Native.hick_editor_markdown_literals(Handle);
            if (index.IsInvalid) return [];
            var data = Native.hick_editor_markdown_tables_data(index, out var length);
            if (data == 0 || length == 0) return [];
            var bytes = new byte[checked((int)length)];
            Marshal.Copy(data, bytes, 0, bytes.Length);
            return (JsonSerializer.Deserialize<long[][]>(bytes) ?? [])
                .Select(range => new SourceSpan(range[0], range[1])).ToArray();
        }

        private static MarkdownBlock[] DecodeMarkdown(MarkdownIndexHandle index)
        {
            if (index.IsInvalid) return [];
            var data = Native.hick_editor_markdown_tables_data(index, out var length);
            if (data == 0 || length == 0) return [];
            var bytes = new byte[checked((int)length)];
            Marshal.Copy(data, bytes, 0, bytes.Length);
            return JsonSerializer.Deserialize<MarkdownBlock[]>(bytes) ?? [];
        }

        internal SourceSpan? Line(long index)
        {
            if (index < 0 || Native.hick_editor_line_utf16(Handle, (nuint)index, out var range) != 0)
                return null;
            return new SourceSpan(checked((long)range.Start), checked((long)range.End));
        }

        internal long? LineAt(long offset)
        {
            if (offset < 0 || Native.hick_editor_line_at(Handle, (nuint)offset, out var line) != 0)
                return null;
            return checked((long)line);
        }

        internal string? Read(SourceSpan span)
        {
            if (span.Start < 0 || span.End < span.Start ||
                Native.hick_editor_utf8_range(Handle, (nuint)span.Start, (nuint)span.End, out var bytes) != 0)
                return null;

            var output = new byte[checked((int)(bytes.End - bytes.Start))];
            if (Native.hick_editor_read_utf8(Handle, bytes.Start, bytes.End, output, (nuint)output.Length) != 0)
                return null;
            return Utf8.GetString(output);
        }

        internal SourceSpan? FindLiteral(string query, SourceSpan selection, bool backward, bool matchCase,
                                         CancellationToken cancellation)
        {
            cancellation.ThrowIfCancellationRequested();
            var length = Length;
            if (query.Length == 0 || query.Length > length || selection.Start < 0 ||
                selection.End < selection.Start || selection.End > length) return null;
            byte[] needle;
            try { needle = Utf8.GetBytes(query); }
            catch (EncoderFallbackException) { return null; }
            var width = query.Length;
            var step = Math.Max(65_536L, width);
            var comparison = matchCase ? StringComparison.Ordinal : StringComparison.OrdinalIgnoreCase;
            SourceSpan? nativeMatch = null;
            Native.MatchVisitor visit = (_, range) =>
            {
                nativeMatch = new SourceSpan((long)range.Start, (long)range.End);
                return false;
            };
            long ScalarFloor(long point) => LineAt(point).HasValue ? point : point - 1;

            SourceSpan? Scan(long from, long to, long ceiling)
            {
                var edge = backward ? to : from;
                while (backward ? edge > from : edge < to)
                {
                    cancellation.ThrowIfCancellationRequested();
                    var first = backward ? ScalarFloor(Math.Max(from, edge - step)) : edge;
                    var last = backward ? edge : ScalarFloor(Math.Min(to, edge + step));
                    // A match starting at last cannot fit in this window. The remainder
                    // of a match that started before last can still cross the boundary.
                    var end = ScalarFloor(Math.Min(ceiling, last + width - 1));
                    if (!backward && matchCase)
                    {
                        nativeMatch = null;
                        if (Native.hick_editor_visit_literal_utf16(Handle, (nuint)first, (nuint)end,
                            needle, (nuint)needle.Length, 0, visit) == 0 && nativeMatch is { } found)
                            return found;
                    }
                    else if (Read(new SourceSpan(first, end)) is { } text)
                    {
                        var offset = backward ? text.LastIndexOf(query, comparison) : text.IndexOf(query, comparison);
                        if (offset >= 0) return new SourceSpan(first + offset, first + offset + width);
                    }
                    edge = backward ? first : last;
                }
                return null;
            }

            var origin = ScalarFloor(backward ? selection.Start : selection.End);
            return backward ? Scan(0, origin, origin) ?? Scan(0, length, length)
                : Scan(origin, length, length) ?? Scan(0, origin, length);
        }

        internal bool SplitsCrlf(long offset) => offset > 0 && offset < Length &&
            Read(new SourceSpan(offset - 1, offset + 1)) == "\r\n";

        internal SourceSpan[]? FindAllLiterals(string query, bool matchCase, CancellationToken cancellation,
            int limit = MatchLimit)
        {
            cancellation.ThrowIfCancellationRequested();
            if (query.Length == 0) return [];
            byte[] needle;
            try { needle = Utf8.GetBytes(query); }
            catch (EncoderFallbackException) { return []; }

            var results = new List<SourceSpan>();
            var length = Length;
            var cut = 0L;
            bool Add(long start, long end)
            {
                if (start >= cut || cancellation.IsCancellationRequested) return false;
                results.Add(new SourceSpan(start, end));
                return results.Count <= limit;
            }
            Native.MatchVisitor visit = (_, range) => Add((long)range.Start, (long)range.End);
            long ScalarFloor(long point) => LineAt(point).HasValue ? point : point - 1;
            for (var start = 0L; start < length;)
            {
                cancellation.ThrowIfCancellationRequested();
                cut = ScalarFloor(Math.Min(length, start + 65_536));
                var end = ScalarFloor(Math.Min(length, cut + query.Length - 1));
                if (matchCase)
                {
                    if (Native.hick_editor_visit_literal_utf16(Handle, (nuint)start, (nuint)end, needle,
                        (nuint)needle.Length, 0, visit) != 0) return [];
                }
                else if (Read(new SourceSpan(start, end)) is { } text)
                {
                    for (var offset = 0; offset <= text.Length - query.Length;)
                    {
                        var found = text.IndexOf(query, offset, StringComparison.OrdinalIgnoreCase);
                        if (found < 0 || !Add(start + found, start + found + query.Length)) break;
                        offset = found + query.Length;
                    }
                }
                cancellation.ThrowIfCancellationRequested();
                if (results.Count > limit) return null;
                start = results.Count == 0 ? cut : Math.Max(cut, results[^1].End);
            }
            return results.ToArray();
        }

        public void Dispose() => Handle.Dispose();
    }
}

</winhost:copy>

Use safe handles for the document and each snapshot. The C ABI counts input
and output bytes explicitly so embedded NUL remains readable.

<winhost:copy id="editor-windows-ffi">
internal sealed record MarkdownBlock(
    [property: JsonPropertyName("first")] long First,
    [property: JsonPropertyName("end")] long End,
    [property: JsonPropertyName("rows")] MarkdownCell[][]? Rows,
    [property: JsonPropertyName("equation")] string? Equation,
    [property: JsonPropertyName("inline")] long[]? Inline)
{
    internal SourceSpan? InlineSpan => Inline is [var start, var end] && start >= 0 && end > start
        ? new SourceSpan(start, end) : null;
}

internal sealed record MarkdownCell(
    [property: JsonPropertyName("text")] string Text,
    [property: JsonPropertyName("range")] long[]? Range)
{
    internal SourceSpan? Span => Range is [var start, var end] && start >= 0 && end > start
        ? new SourceSpan(start, end) : null;
}

internal sealed class MarkdownPreviewIndex
{
    private readonly record struct Entry(long Start, long End, MarkdownBlock Block);
    private readonly Entry[] blocks;
    private readonly Entry[] formulas;

    internal static MarkdownPreviewIndex Empty { get; } = new([]);
    internal bool IsEmpty => blocks.Length == 0 && formulas.Length == 0;
    internal bool HasInline => formulas.Length != 0;

    internal MarkdownPreviewIndex(IEnumerable<MarkdownBlock> source)
    {
        var rails = new List<Entry>();
        var inline = new List<Entry>();
        foreach (var block in source)
        {
            if (block.Inline is null) rails.Add(new Entry(block.First, block.First + 1, block));
            else if (block.InlineSpan is { } span) inline.Add(new Entry(span.Start, span.End, block));
        }
        blocks = rails.OrderBy(entry => entry.Start).ToArray();
        formulas = inline.OrderBy(entry => entry.Start).ToArray();
    }

    internal IEnumerable<MarkdownBlock> BlocksIn(long first, long end) => InRange(blocks, first, end);
    internal IEnumerable<MarkdownBlock> InlineIn(SourceSpan offsets) => InRange(formulas, offsets.Start, offsets.End);

    private static IEnumerable<MarkdownBlock> InRange(Entry[] entries, long first, long end)
    {
        var low = 0;
        var high = entries.Length;
        while (low < high)
        {
            var middle = low + (high - low) / 2;
            if (entries[middle].Start < first) low = middle + 1;
            else high = middle;
        }
        for (var i = low; i < entries.Length && entries[i].Start < end; i++)
        {
            if (entries[i].End <= end) yield return entries[i].Block;
        }
    }
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeRange
{
    internal nuint Start;
    internal nuint End;
}

internal sealed class BufferHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_close(handle);
        return true;
    }
}

internal sealed class SnapshotHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_release(handle);
        return true;
    }
}

internal sealed class ReplicaHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_replica_close(handle);
        return true;
    }
}

internal sealed class BlobHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_blob_close(handle);
        return true;
    }
}

internal sealed class MarkdownIndexHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_markdown_tables_close(handle);
        return true;
    }
}

internal sealed class CodeWrapHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_code_wrap_index_close(handle);
        return true;
    }
}

internal sealed class WrapHandle() : SafeHandleZeroOrMinusOneIsInvalid(true)
{
    protected override bool ReleaseHandle()
    {
        Native.hick_editor_wrap_close(handle);
        return true;
    }
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeWrapRow
{
    internal nuint Start, End, Next;
    internal uint Indent;
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeLinkedField { internal nuint From, To, Index, Id, Parent; }

[StructLayout(LayoutKind.Sequential)]
internal struct NativeLinkedReplacement { internal nuint From, To, Copies; }

[StructLayout(LayoutKind.Sequential)]
internal struct NativeSourcePair
{
    internal nuint Open, Close;
    internal uint Opening, Closing;
}

[StructLayout(LayoutKind.Sequential)]
internal struct NativeSourcePairPlan
{
    internal const uint Insert = 1, Skip = 2;
    internal uint Kind, Closing;
    internal NativeRange Edit, Selection;
}

internal static class Native
{
    private const string Library = "hick_editor";

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_plan_source_pair(SnapshotHandle snapshot, byte[] path, nuint length,
        nuint anchor, nuint caret, uint key, nint known, out NativeSourcePairPlan plan);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_plan_source_pair(SnapshotHandle snapshot, byte[] path, nuint length,
        nuint anchor, nuint caret, uint key, in NativeSourcePair known, out NativeSourcePairPlan plan);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal delegate bool MatchVisitor(nint context, NativeRange range);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_visit_literal_utf16(SnapshotHandle snapshot, nuint start, nuint end,
        byte[] needle, nuint length, nint context, MatchVisitor visit);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern ReplicaHandle hick_editor_replica_open_with_history(uint clientId);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_replica_close(nint replica);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern SnapshotHandle hick_editor_replica_snapshot(ReplicaHandle replica);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_replace(ReplicaHandle replica, SnapshotHandle snapshot,
        nuint start, nuint end, byte[] bytes, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_replace_utf16_many(ReplicaHandle replica,
        SnapshotHandle snapshot, byte[] packed, nuint length, nuint count);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_vector(ReplicaHandle replica);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_diff(ReplicaHandle replica, byte[] vector, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_replica_apply(ReplicaHandle replica, byte[] update, nuint length);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate void ReplicaObserver(nint context, NativeRange range, nint text, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_replica_apply_observed(ReplicaHandle replica, byte[] update, nuint length,
        nint context, ReplicaObserver observe);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_replica_can_replay_history(ReplicaHandle replica, [MarshalAs(UnmanagedType.I1)] bool undo);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_replay_history(ReplicaHandle replica, [MarshalAs(UnmanagedType.I1)] bool undo);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_replay_history_observed(ReplicaHandle replica,
        [MarshalAs(UnmanagedType.I1)] bool undo, nint context, ReplicaObserver observe);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BlobHandle hick_editor_replica_anchor(ReplicaHandle replica, SnapshotHandle snapshot,
        nuint offset, [MarshalAs(UnmanagedType.I1)] bool right);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_replica_resolve(ReplicaHandle replica, byte[] anchor, nuint length, out nuint offset);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_blob_data(BlobHandle blob);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint hick_editor_blob_len(BlobHandle blob);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_blob_close(nint blob);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal delegate bool WrapMeasure(nint context, nuint byteOffset, out uint width);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern WrapHandle hick_editor_wrap_prose(byte[] source, nuint length, uint width,
        [MarshalAs(UnmanagedType.I1)] bool balanced, nint context, WrapMeasure measure);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern WrapHandle hick_editor_wrap_code(byte[] source, nuint length, uint width,
        uint indent, nint context, WrapMeasure measure);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern CodeWrapHandle hick_editor_code_wrap_index_snapshot(SnapshotHandle snapshot, nuint start, nuint end);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_code_wrap_index_close(nint index);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern WrapHandle hick_editor_code_wrap_window(CodeWrapHandle index, nuint start, nuint end,
        uint width, uint indent, nint context, WrapMeasure measure);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint hick_editor_wrap_count(WrapHandle rows);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_wrap_row(WrapHandle rows, nuint index, out NativeWrapRow row);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_wrap_close(nint rows);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern BufferHandle hick_editor_open(byte[] input, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_close(nint buffer);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern SnapshotHandle hick_editor_snapshot(BufferHandle buffer);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_snapshot_equal(SnapshotHandle first, SnapshotHandle second);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MarkdownIndexHandle hick_editor_markdown_literals(SnapshotHandle snapshot);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MarkdownIndexHandle hick_editor_markdown_blocks(SnapshotHandle snapshot);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MarkdownIndexHandle hick_editor_markdown_rich(SnapshotHandle snapshot);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern MarkdownIndexHandle hick_editor_markdown_opening(SnapshotHandle snapshot,
        [MarshalAs(UnmanagedType.I1)] bool equations, [MarshalAs(UnmanagedType.I1)] bool inlineMath);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_markdown_cell_is_literal(byte[] data, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_markdown_tables_data(MarkdownIndexHandle index, out nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_markdown_tables_close(nint index);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_release(nint snapshot);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint hick_editor_utf16_length(SnapshotHandle snapshot);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint hick_editor_line_count(SnapshotHandle snapshot);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_line_utf16(SnapshotHandle snapshot, nuint line, out NativeRange span);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_line_at(SnapshotHandle snapshot, nuint offset, out nuint line);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_utf8_range(SnapshotHandle snapshot, nuint start, nuint end, out NativeRange bytes);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_read_utf8(SnapshotHandle snapshot, nuint start,
        nuint end, [Out] byte[] output, nuint capacity);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_replace(BufferHandle buffer, SnapshotHandle snapshot,
        nuint start, nuint end, byte[] input, nuint length);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_replace_utf16_many(BufferHandle buffer,
        SnapshotHandle snapshot, byte[] packed, nuint length, nuint count);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern SnapshotHandle hick_editor_preview_replace_utf16_many(
        SnapshotHandle snapshot, byte[] packed, nuint length, nuint count);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern int hick_editor_restore(BufferHandle buffer, SnapshotHandle snapshot, SnapshotHandle prepared);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_validate_linked_fields_v2(SnapshotHandle snapshot,
        byte[]? packed, nuint length, nuint count, NativeLinkedField[] fields, nuint fieldCount);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nuint hick_editor_plan_linked_edit_v2(SnapshotHandle snapshot, NativeLinkedField[] fields,
        nuint fieldCount, nuint active, NativeRange range, byte[] text, nuint length,
        [Out] NativeLinkedField[] next, out nuint retained, [Out] NativeLinkedReplacement[] edits, out nuint caret);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    internal static extern bool hick_editor_validate_transformed_fields(SnapshotHandle snapshot, byte[]? packed,
        nuint length, nuint count, byte[] fields, nuint fieldLength);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_plan_transformed_edit(SnapshotHandle snapshot, byte[] fields, nuint fieldLength,
        nuint active, NativeRange range, byte[] text, nuint length);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_transformed_edit_json(nint plan, out nuint length);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_step_linked_fields(SnapshotHandle snapshot, byte[] state, nuint length,
        NativeRange range, int direction);

    [DllImport(Library, EntryPoint = "hick_editor_step_linked_fields", CallingConvention = CallingConvention.Cdecl)]
    internal static extern nint hick_editor_validate_linked_scope(nint snapshot, byte[] state, nuint length,
        NativeRange range, int direction);

    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    internal static extern void hick_editor_transformed_edit_release(nint plan);
}
</winhost:copy>

## Translate between native text and source bytes

The optional prose and code modes use GDI to measure eligible authored lines.
The same Rust engine selects breaks for both modes through the C ABI. The
native RichEdit receives visual newlines and continuation indentation. Every
character in one insertion maps to the same source boundary, including when
the selection ends immediately before the visual newline. Clipboard and
history continue to operate on the authored range.

Code mode indexes an immutable Rust snapshot before sharing breaks across
lines. A large snapshot is indexed on a worker, one revision at a time.
RichEdit keeps showing and editing the existing projection during the scan.
Only the current revision can trigger a reflow. Cache its contextual results
at their source positions, since two identical rows can have different legal
breaks. Map the authored ending to the last measured advance.

An oversized source line can fill one native window before the next line
appears. Load a bounded slice around the requested UTF-16 offset, align it
to a Unicode scalar boundary and preserve the authored line ending when a
new line is inserted into the slice. Wrap complete rows throughout the source
window. Keep clipped rows literal so an incomplete code token cannot change
the set of legal break positions.

Keep at most 32,768 authored UTF-16 units in the native window and reserve at
most that many additional display units for wrap separators and indentation.
If all the seams for a row exceed the remaining allowance, keep it literal.
Preserve the original CRLF coordinates while projecting one LF for the
control. Show a visible
control symbol for a standalone CR or NUL so those bytes retain a source
location and cannot be confused with native paragraph breaks or terminators.

<winhost:copy id="editor-windows-source-window">
using System.Text;

namespace Hickory.Editor;

internal readonly record struct LocalSpan(int Start, int End);
internal readonly record struct WindowSelection(long Start, long End, bool BeforeWrap = false, bool Backward = false)
{
    internal SourceSpan Range => new(Start, End);
    internal long Anchor => Backward ? End : Start;
    internal long Caret => Backward ? Start : End;
    internal static WindowSelection Directed(long anchor, long caret, bool beforeWrap = false) =>
        new(Math.Min(anchor, caret), Math.Max(anchor, caret), beforeWrap, anchor > caret);
    public static implicit operator WindowSelection(SourceSpan range) => new(range.Start, range.End);
}
internal enum LineMotion { Start, End, Left, Right }

/// <summary>Optional Rust line breaking for the mounted native editor.</summary>
public enum SoftWrap { Off, Prose, Code }

internal static class MeasuredWrap
{
    private static readonly UTF8Encoding Utf8 = new(false, true);

    internal static uint[]? ScalarAdvances(string line, ReadOnlySpan<int> extents, uint total)
    {
        var perUnit = extents.Length == line.Length;
        var widths = new uint[line.Length + 1];
        var unit = 0;
        var entry = 0;
        uint previous = 0;
        foreach (var rune in line.EnumerateRunes())
        {
            unit += rune.Utf16SequenceLength;
            entry = perUnit ? unit : entry + 1;
            if (entry > extents.Length || extents[entry - 1] < 0 || (uint)extents[entry - 1] < previous) return null;
            widths[unit] = previous = (uint)extents[entry - 1];
        }
        return entry == extents.Length && previous == total ? widths : null;
    }

    internal static int[] Breaks(string line, uint[] advances, uint width, uint indent, SoftWrap mode,
        CodeWrapHandle? context = null, SourceSpan range = default)
    {
        if (advances.Length != line.Length + 1 || advances[0] != 0) return [];
        return Breaks(line, offset => advances[offset], width, indent, mode, context, range);
    }

    internal static int[] Breaks(string line, Func<int, uint?> advance, uint width, uint indent, SoftWrap mode,
        CodeWrapHandle? context = null, SourceSpan range = default)
    {
        if (mode == SoftWrap.Off || line.Length is 0 or > TextWindow.Limit || width <= indent ||
            line.Contains('\n') || line.Contains('\r')) return [];
        byte[] source;
        try { source = Utf8.GetBytes(line); }
        catch (EncoderFallbackException) { return []; }
        var ending = range.End - range.Start - line.Length;
        if (mode != SoftWrap.Code || ending is < 0 or > 2 || line.Contains('\u240d') || line.Contains('\u2400'))
            context = null;
        var offsets = new int[source.Length + 1 + (context is null ? 0 : (int)ending)];
        Array.Fill(offsets, -1);
        var utf8 = 0;
        var utf16 = 0;
        foreach (var rune in line.EnumerateRunes())
        {
            offsets[utf8] = utf16;
            utf8 += rune.Utf8SequenceLength;
            utf16 += rune.Utf16SequenceLength;
        }
        offsets[utf8] = utf16;
        for (var i = utf8 + 1; i < offsets.Length; i++) offsets[i] = utf16;
        bool Measure(nint _, nuint at, out uint value)
        {
            value = 0;
            if (at >= (nuint)offsets.Length || offsets[(int)at] < 0 ||
                advance(offsets[(int)at]) is not uint measured) return false;
            value = measured;
            return true;
        }
        try
        {
            using var rows = context is not null
                ? Native.hick_editor_code_wrap_window(context, (nuint)range.Start, (nuint)range.End, width, indent, 0, Measure)
                : mode == SoftWrap.Code
                ? Native.hick_editor_wrap_code(source, (nuint)source.Length, width, indent, 0, Measure)
                : Native.hick_editor_wrap_prose(source, (nuint)source.Length, width, true, 0, Measure);
            if (rows.IsInvalid) return [];
            var count = Native.hick_editor_wrap_count(rows);
            if (count <= 1 || count > (nuint)line.Length) return [];
            var breaks = new int[(int)count - 1];
            for (var index = 0; index < breaks.Length; index++)
            {
                if (!Native.hick_editor_wrap_row(rows, (nuint)index, out var row) ||
                    row.Next >= (nuint)source.Length || offsets[(int)row.Next] <= 0) return [];
                breaks[index] = offsets[(int)row.Next];
            }
            return breaks;
        }
        catch (EntryPointNotFoundException) { return []; }
    }
}

internal sealed class TextWindow
{
    internal const int Limit = 32_768;
    private readonly List<int> removedCr = [];
    private readonly bool clippedCrlf;
    private readonly bool clipsFirstLine;
    private readonly bool clipsLastLine;
    internal readonly record struct Seam(int Source, int Start, int End);
    private readonly Seam[] seams = [];

    internal long First { get; }
    internal long Last { get; }
    internal long Start { get; }
    internal long End => Source(Text.Length);
    internal string Text { get; }
    internal bool HasWraps => seams.Length != 0;

    private TextWindow(long first, long last, long start, string raw, bool clippedCrlf, bool clipsFirstLine, bool clipsLastLine)
    {
        First = first;
        Last = last;
        Start = start;
        this.clippedCrlf = clippedCrlf;
        this.clipsFirstLine = clipsFirstLine;
        this.clipsLastLine = clipsLastLine;
        var shown = new StringBuilder(raw.Length);
        for (var i = 0; i < raw.Length; i++)
        {
            var value = raw[i];
            if (value == '\r' && i + 1 < raw.Length && raw[i + 1] == '\n')
            {
                removedCr.Add(shown.Length);
                shown.Append('\n');
                i++;
            }
            else
            {
                shown.Append(value switch { '\r' => '\u240d', '\0' => '\u2400', _ => value });
            }
        }
        Text = shown.ToString();
    }

    private TextWindow(TextWindow raw, string text, Seam[] seams)
    {
        (First, Last, Start, Text) = (raw.First, raw.Last, raw.Start, text);
        removedCr = raw.removedCr;
        clippedCrlf = raw.clippedCrlf;
        clipsFirstLine = raw.clipsFirstLine;
        clipsLastLine = raw.clipsLastLine;
        this.seams = seams;
    }

    internal TextWindow Wrap(Func<string, int[]> measure, int indent) => Wrap((text, _) => measure(text), indent);

    internal TextWindow Wrap(Func<string, SourceSpan, int[]> measure, int indent)
    {
        if (HasWraps) throw new InvalidOperationException("Project wraps from the authored window.");
        var markers = new List<Seam>();
        var projected = new StringBuilder(Text.Length);
        var lineStart = 0;
        var remaining = Limit;
        var seamWidth = indent + 1;
        while (lineStart < Text.Length)
        {
            var newline = Text.IndexOf('\n', lineStart);
            var lineEnd = newline < 0 ? Text.Length : newline;
            var next = newline < 0 ? lineEnd : lineEnd + 1;
            var consumed = lineStart;
            var complete = (lineStart != 0 || !clipsFirstLine) && (newline >= 0 || !clipsLastLine);
            if (complete && lineEnd > lineStart && remaining >= seamWidth)
            {
                var breaks = measure(Text[lineStart..lineEnd], new SourceSpan(Source(lineStart), Source(next)));
                foreach (var relative in breaks.Length <= remaining / seamWidth ? breaks : Array.Empty<int>())
                {
                    var at = lineStart + relative;
                    if (at <= consumed || at >= lineEnd ||
                        char.IsHighSurrogate(Text[at - 1]) && char.IsLowSurrogate(Text[at])) continue;
                    projected.Append(Text.AsSpan(consumed, at - consumed));
                    var start = projected.Length;
                    projected.Append('\n').Append(' ', indent);
                    markers.Add(new Seam(at, start, projected.Length));
                    remaining -= seamWidth;
                    consumed = at;
                }
            }
            projected.Append(Text.AsSpan(consumed, next - consumed));
            lineStart = next;
        }
        return markers.Count == 0 ? this : new TextWindow(this, projected.ToString(), markers.ToArray());
    }

    internal static TextWindow Load(EditorBuffer.Snapshot snapshot, long first, long last, long? requestedStart = null)
    {
        var row = snapshot.Line(first) ?? throw new ArgumentOutOfRangeException(nameof(first));
        var start = requestedStart is long requested && requested > row.Start
            ? Math.Min(requested, ContentEnd(snapshot, row)) : row.Start;
        if (snapshot.LineAt(start) is null) start--;
        var lineEnd = snapshot.Line(last)?.End ?? throw new ArgumentOutOfRangeException(nameof(last));
        var end = Math.Min(lineEnd, start + Limit);
        var raw = snapshot.Read(new SourceSpan(start, end))
            ?? snapshot.Read(new SourceSpan(start, end - 1))
            ?? throw new InvalidOperationException("The source window could not be decoded.");
        end = start + raw.Length;
        // The prefix cap may fall between CR and LF. Leave that break for the
        // next window rather than exposing the CR as a standalone control.
        if (end < lineEnd && raw.EndsWith('\r') && snapshot.Read(new SourceSpan(end, end + 1)) == "\n")
        {
            raw = raw[..^1];
            end--;
        }
        var lastVisible = Math.Min(last, snapshot.LineAt(end) ?? first);
        var clippedCrlf = end < row.End && row.End - ContentEnd(snapshot, row) == 2;
        return new TextWindow(first, lastVisible, start, raw, clippedCrlf, start != row.Start, end < lineEnd);
    }

    internal static TextWindow AtOffset(EditorBuffer.Snapshot snapshot, long line, long offset)
    {
        var row = snapshot.Line(line) ?? throw new ArgumentOutOfRangeException(nameof(line));
        return Load(snapshot, line, line, Math.Max(row.Start, offset - Limit / 2));
    }

    internal static long ContentEnd(EditorBuffer.Snapshot snapshot, SourceSpan row)
    {
        if (row.End == row.Start || snapshot.Read(new SourceSpan(row.End - 1, row.End)) != "\n") return row.End;
        return row.End - (row.End - row.Start >= 2 &&
            snapshot.Read(new SourceSpan(row.End - 2, row.End - 1)) == "\r" ? 2 : 1);
    }

    internal long? BoundaryTarget(EditorBuffer.Snapshot snapshot, long caret, LineMotion motion)
    {
        if (snapshot.LineAt(caret) is not long line || snapshot.Line(line) is not { } row ||
            row.End - row.Start <= Limit) return null;
        var end = ContentEnd(snapshot, row);
        var target = motion switch
        {
            LineMotion.Start when Local(row.Start) is null => row.Start,
            LineMotion.End when Local(end) is null => end,
            LineMotion.Left when caret == Start && caret > row.Start => caret - 1,
            LineMotion.Right when caret == End && caret < end => caret + 1,
            _ => caret,
        };
        if (target == caret) return null;
        return snapshot.LineAt(target) is not null ? target : target + (target < caret ? -1 : 1);
    }

    internal long Source(int local)
    {
        if (PreviousSeam(local) is { } seam) local = seam.Source + Math.Max(0, local - seam.End);
        var index = removedCr.BinarySearch(local);
        return Start + local + (index < 0 ? ~index : index);
    }

    private Seam? PreviousSeam(int local)
    {
        var low = 0;
        var high = seams.Length;
        while (low < high)
        {
            var middle = low + (high - low) / 2;
            if (seams[middle].Start <= local) low = middle + 1;
            else high = middle;
        }
        return low > 0 ? seams[low - 1] : null;
    }

    internal Seam? WrapBoundary(int local) =>
        PreviousSeam(local) is { } seam && local <= seam.End ? seam : null;

    internal bool IntersectsWrap(LocalSpan range) => range.Start < range.End &&
        PreviousSeam(range.End - 1) is { } seam && seam.End > range.Start;

    internal int? Local(long source, bool beforeWrap = false)
    {
        var low = 0;
        var high = Text.Length;
        while (low < high)
        {
            var middle = low + (high - low) / 2;
            if (Source(middle) < source) low = middle + 1;
            else high = middle;
        }
        if (low > 0 && low < Text.Length && char.IsHighSurrogate(Text[low - 1]) &&
            char.IsLowSurrogate(Text[low])) return null;
        if (Source(low) != source) return null;
        return !beforeWrap && WrapBoundary(low) is { } seam ? seam.End : low;
    }

    internal WindowSelection Selection(LocalSpan local) => new(
        Source(local.Start), Source(local.End),
        local.Start == local.End && WrapBoundary(local.Start)?.Start == local.Start);

    internal LocalSpan Project(WindowSelection selected)
    {
        var start = Math.Clamp(selected.Start, Start, End);
        var end = Math.Clamp(selected.End, Start, End);
        var collapsed = selected.Start == selected.End;
        var localStart = Local(start, beforeWrap: collapsed && selected.BeforeWrap) ?? 0;
        if (collapsed) return new LocalSpan(localStart, localStart);
        return new LocalSpan(localStart, Local(end, beforeWrap: start < end) ?? localStart);
    }

    internal string SourceReplacement(string replacement) =>
        removedCr.Count == 0 && !clippedCrlf ? replacement : replacement.Replace("\n", "\r\n", StringComparison.Ordinal);

    internal string? OversizedNativePaste(string clipboard, int selectedUnits)
    {
        var available = Limit - (Text.Length - selectedUnits);
        if (clipboard.Length <= available) return null;
        var native = clipboard.Replace("\r\n", "\n", StringComparison.Ordinal).Replace('\r', '\n');
        return native.Length > available ? SourceReplacement(native) : null;
    }
}

</winhost:copy>

Prefer a confirmed pre-input selection to a text difference. That keeps
insertions in repeated text at the intended position. When the control
reports a wider change, derive the affected span from both window values and
check both UTF-16 endpoints.

<winhost:copy id="editor-windows-edit-range">
internal readonly record struct TextEdit(LocalSpan Before, string Text)
{
    internal static string? CommittedCharacter(EditorBuffer.Snapshot snapshot, long start, char value, char? high)
    {
        if (char.IsLowSurrogate(value))
            return high is char first && char.IsHighSurrogate(first) ? new string([first, value]) : null;
        if (value is '\r' or '\n')
        {
            if (snapshot.LineAt(start) is long line && snapshot.Line(line) is { } row &&
                row.End - TextWindow.ContentEnd(snapshot, row) == 2) return "\r\n";
            return "\n";
        }
        return char.IsSurrogate(value) || (char.IsControl(value) && value != '\t') ? null : value.ToString();
    }

    internal static TextEdit Find(string before, string after, LocalSpan? target)
    {
        if (target is { } range && range.Start >= 0 && range.Start <= range.End && range.End <= before.Length)
        {
            var end = after.Length - (before.Length - range.End);
            if (end >= range.Start && end <= after.Length &&
                !SplitsScalar(before, range.Start) && !SplitsScalar(after, range.Start) &&
                !SplitsScalar(before, range.End) && !SplitsScalar(after, end) &&
                before.AsSpan(0, range.Start).SequenceEqual(after.AsSpan(0, range.Start)) &&
                before.AsSpan(range.End).SequenceEqual(after.AsSpan(end)))
                return new TextEdit(range, after[range.Start..end]);
        }

        var start = 0;
        var common = Math.Min(before.Length, after.Length);
        while (start < common && before[start] == after[start]) start++;
        if (SplitsScalar(before, start) || SplitsScalar(after, start)) start--;
        var suffix = 0;
        while (suffix < common - start && before[^(suffix + 1)] == after[^(suffix + 1)]) suffix++;
        if (SplitsScalar(before, before.Length - suffix) || SplitsScalar(after, after.Length - suffix)) suffix--;
        return new TextEdit(new LocalSpan(start, before.Length - suffix), after[start..(after.Length - suffix)]);
    }

    private static bool SplitsScalar(string value, int offset) =>
        offset > 0 && offset < value.Length && char.IsHighSurrogate(value[offset - 1]) && char.IsLowSurrogate(value[offset]);
}
</winhost:copy>

## Mount the live WinForms editor

Construct a reusable UserControl with a native text field. Keep its
snapshot while the visible window is active. Programmatic navigation can
seek to a source line and optionally place the caret there.

The workspace host receives exact UTF-16 edits after the native control commits
them. A full source replacement carries the revision the host observed. Refuse
stale replacements and retire queued notifications when the host installs a new
source so a notification cannot become an edit of that source.

A replica editor starts empty or displays a saved preview immediately.
The preview stays read-only until the server's seed matches its exact bytes.
Use state vectors to catch up after a reconnect.
Call the replica methods on the control's UI thread and retry a busy merge
after RichEdit completes its current input.

Find owns a retained snapshot while the worker scans bounded windows.
Replace All keeps one revision for the entire search, including matches across
window boundaries. Before writing, it prepares the sparse inverse ranges that
Undo will need. One Rust transaction then applies every match, and a room
mirrors the edits from the end of the source so earlier offsets stay valid.
The WinForms panel floats over the editor and accepts a result only while
its source, selection and request are current. Replace the selected match
through the same guarded edit and room history used by native input.

Linked completion fields keep their source ranges alongside native Undo
and Redo selections. Rust checks every mirror against the retained
snapshot and previews the complete edit. While RichEdit delivers a text
change, defer the projection of the new window until that callback
finishes. The workspace receives one batch for all mirrored replacements.

Occurrence marks live with the source snapshot that supplied their
positions. Paint the visible ranges using RichEdit's character coordinates
without changing its selection or character formatting. The same source
ranges drive occurrence navigation even when the destination is offscreen.
Delimiter underlines use those coordinates too. Semantic foreground colours
are native character formatting on the projected window. Preserve the
selection and scroll position while repainting, mix the authored-range
fade into overlapping token colours, and wait for composition to finish.

The workspace supplies the current file path when the source is attached or
renamed. After completion arbitration, RichEdit sends a typed delimiter or
Backspace to the shared snapshot planner. The control applies the returned
replacement through its existing batch history. It maps tracked delimiters
through the exact published ranges and clears them on a source replacement.
For call hints, the batch notification includes the original typed opener
and the caret now inside the pair.

Keep font choices on the native source control. RichEdit paints the base
font and revision-matched literal runs in the same selection and scroll
preserving operation as source colors. The preview worker computes the runs
off the UI thread.

<winhost:copy id="editor-windows-mount">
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

</winhost:copy>

## Connect the replica to a Hickory room

The control holds writes during initial admission. A session stays tied to
one endpoint so it cannot carry edits into a different document. During a
network outage, an admitted editor stays writable. A new connection asks
for the server's state vector to recover queued and offline edits.
On a saved-source mismatch, report `PreviewConflict` and leave the mounted
preview readable. An exact match switches the backing snapshot without
reinstalling the native text window or moving the caret.

Read and apply updates in arrival order. When RichEdit is composing, wait
for the same source update to become admissible. Bound the wire message
and outgoing queue so an interrupted connection cannot grow without limit.
A connection that falls behind starts state-vector sync again. Incoming
updates never call the local update event.

<winhost:copy id="editor-windows-room-entry">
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

</winhost:copy>

Keep the wire reader independent of WinForms so the managed fixture can run
the actual transport against Hickory's server. Only the receiving loop
calls the target's state vector, diff and merge operations. The writer
serializes WebSocket sends and never touches an editor.

The workspace can defer first admission until its saved-source check returns.
Once admitted, remote transactions and actor history report ordered UTF-16
replacements. Each range applies to the text left by the preceding replacement.

<winhost:copy id="editor-windows-room-transport">
using System.Net.WebSockets;
using System.Text.Json;
using System.Threading.Channels;

namespace Hickory.Editor;

public enum ReplicaMergeResult { Refused, Unchanged, Applied, Busy }
public enum ReplicaRoomState { Connecting, Synced, Offline, Closed, Failed, PreviewConflict }

internal sealed class RoomConnection(Uri address, Func<byte[]?> stateVector, Func<byte[], byte[]?> updateSince,
    Func<byte[], ReplicaMergeResult> apply, Action<Action<byte[]>> subscribe, Action<Action<byte[]>> unsubscribe,
    RoomPresence? presence = null)
{
    private const int Limit = 16 * 1024 * 1024;
    private const int Awareness = -1, StepOne = 0, StepTwo = 1, Update = 2;

    internal static void CheckAddress(Uri address)
    {
        if (!address.IsAbsoluteUri || address.Scheme is not ("ws" or "wss") || address.Host.Length == 0)
            throw new ArgumentException("A Hickory room requires a WebSocket endpoint.", nameof(address));
    }

    internal async Task RunAsync(bool admitted, Action<ReplicaRoomState> notify, CancellationToken cancellationToken,
        Func<bool>? admitPreview = null, Func<CancellationToken, Task<bool>>? authorize = null)
    {
        try
        {
            while (!cancellationToken.IsCancellationRequested)
            {
                notify(ReplicaRoomState.Connecting);
                var conflict = false;
                async Task<bool> Admit(CancellationToken token)
                {
                    if (!admitted && authorize is not null && !await authorize(token)) { conflict = true; return false; }
                    token.ThrowIfCancellationRequested();
                    if (admitPreview?.Invoke() == false) { conflict = true; return false; }
                    admitted = true;
                    notify(ReplicaRoomState.Synced);
                    return true;
                }
                try { await ConnectAsync(() => admitted, Admit, cancellationToken); }
                catch (WebSocketException) when (!cancellationToken.IsCancellationRequested) { }
                catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested) { }
                if (cancellationToken.IsCancellationRequested) break;
                if (conflict) { notify(ReplicaRoomState.PreviewConflict); return; }
                notify(ReplicaRoomState.Offline);
                await Task.Delay(1000, cancellationToken);
            }
        }
        catch (OperationCanceledException) when (cancellationToken.IsCancellationRequested) { }
        catch (WebSocketException) when (cancellationToken.IsCancellationRequested) { }
        catch (InvalidDataException)
        {
            notify(ReplicaRoomState.Failed);
            throw;
        }
        notify(ReplicaRoomState.Closed);
    }

    private async Task ConnectAsync(Func<bool> isAdmitted, Func<CancellationToken, Task<bool>> admit, CancellationToken cancellationToken)
    {
        using var socket = new ClientWebSocket();
        using var lifetime = new CancellationTokenSource();
        lifetime.CancelAfter(TimeSpan.FromSeconds(8));
        var token = lifetime.Token;
        socket.Options.KeepAliveInterval = TimeSpan.FromSeconds(10);
        socket.Options.KeepAliveTimeout = TimeSpan.FromSeconds(8);
        using (cancellationToken.Register(lifetime.Cancel))
            await socket.ConnectAsync(address, token);
        var outbound = Channel.CreateBounded<byte[]>(new BoundedChannelOptions(64) { SingleReader = true });
        var queuedBytes = 0;
        var joined = 0;
        void Queue(byte[] packet)
        {
            var count = Interlocked.Add(ref queuedBytes, packet.Length);
            if (count <= Limit && outbound.Writer.TryWrite(packet)) return;
            Interlocked.Add(ref queuedBytes, -packet.Length);
            if (!cancellationToken.IsCancellationRequested) lifetime.Cancel();
        }
        void Send(int kind, byte[] data)
        {
            if (data.Length > Limit - 8) throw new InvalidDataException("Room update exceeds its wire limit.");
            Queue(RoomWire.Frame(kind, data));
        }
        void LocalEdit(byte[] update)
        {
            // An offline edit remains in Yrs if this connection has retired.
            if (token.IsCancellationRequested || cancellationToken.IsCancellationRequested) return;
            if (update.Length > Limit - 8) { lifetime.Cancel(); return; }
            Send(Update, update);
        }
        async Task WriteAsync()
        {
            await foreach (var packet in outbound.Reader.ReadAllAsync(token).ConfigureAwait(false))
            {
                Interlocked.Add(ref queuedBytes, -packet.Length);
                await socket.SendAsync(packet.AsMemory(), WebSocketMessageType.Binary, true, token).ConfigureAwait(false);
            }
        }

        async Task ReadAsync()
        {
            var chunk = new byte[8192];
            while (!token.IsCancellationRequested)
            {
                using var message = new MemoryStream();
                ValueWebSocketReceiveResult part;
                do
                {
                    part = await socket.ReceiveAsync(chunk.AsMemory(), token);
                    if (part.MessageType == WebSocketMessageType.Close) return;
                    if (message.Length + part.Count > Limit) throw new InvalidDataException("Room message exceeds its wire limit.");
                    message.Write(chunk, 0, part.Count);
                } while (!part.EndOfMessage);
                if (part.MessageType != WebSocketMessageType.Binary) continue;
                foreach (var (kind, data) in Frames(message.ToArray()))
                {
                    if (cancellationToken.IsCancellationRequested) return;
                    if (kind == Awareness) { presence?.Receive(data); continue; }
                    if (kind == StepOne)
                    {
                        if (isAdmitted()) Send(StepTwo, updateSince(data) ?? throw new InvalidDataException("Invalid server state vector."));
                        continue;
                    }
                    ReplicaMergeResult result;
                    do
                    {
                        token.ThrowIfCancellationRequested();
                        result = apply(data);
                        if (result == ReplicaMergeResult.Busy) await Task.Delay(30, token);
                    } while (result == ReplicaMergeResult.Busy);
                    if (result == ReplicaMergeResult.Refused) throw new InvalidDataException("The editor refused a room update.");
                    if (kind == StepTwo && joined == 0)
                    {
                        if (!await admit(token)) return;
                        lifetime.CancelAfter(Timeout.InfiniteTimeSpan);
                        Volatile.Write(ref joined, 1);
                    }
                }
            }
        }

        async Task PresenceAsync()
        {
            if (presence is null) return;
            while (!token.IsCancellationRequested && !cancellationToken.IsCancellationRequested)
            {
                if (joined != 0 && presence.Poll() is { } packet && !cancellationToken.IsCancellationRequested)
                    Queue(packet);
                await Task.Delay(100, token);
            }
        }

        // Request history before the writer starts. Local updates then enter
        // the same serialized channel as the protocol replies.
        Send(StepOne, stateVector() ?? throw new InvalidDataException("Missing local state vector."));
        subscribe(LocalEdit);
        using var shutdown = cancellationToken.Register(() =>
        {
            if (Volatile.Read(ref joined) != 0 && presence is not null && !token.IsCancellationRequested)
                Queue(presence.Depart());
            outbound.Writer.TryComplete();
            lifetime.CancelAfter(500);
        });
        var writer = WriteAsync();
        var reader = ReadAsync();
        var pulses = PresenceAsync();
        try
        {
            var completed = presence is null ? await Task.WhenAny(writer, reader) : await Task.WhenAny(writer, reader, pulses);
            if (cancellationToken.IsCancellationRequested && !token.IsCancellationRequested) await writer;
            else await completed;
        }
        finally
        {
            unsubscribe(LocalEdit);
            lifetime.Cancel();
            socket.Abort();
            try { await Task.WhenAll(writer, reader, pulses); }
            catch (OperationCanceledException) { }
            catch (WebSocketException) when (token.IsCancellationRequested) { }
            finally { presence?.Reset(); }
        }
    }

    private static IEnumerable<(int kind, byte[] data)> Frames(byte[] bytes)
    {
        if (bytes.Length == 0 || bytes[0] != 0) yield break;
        var wire = new RoomWire(bytes, 1);
        while (wire.More)
        {
            var envelope = wire.Number();
            if (envelope > 1) yield break;
            var kind = envelope == 0 ? (long)wire.Number() : Awareness;
            var payload = wire.Payload();
            if (kind <= Update) yield return ((int)kind, payload.ToArray());
        }
    }
}

internal sealed class RoomWire(byte[] bytes, int offset = 0)
{
    internal bool More => offset < bytes.Length;

    internal uint Number()
    {
        uint value = 0;
        for (var shift = 0; shift <= 28 && offset < bytes.Length; shift += 7)
        {
            var next = bytes[offset++];
            if (shift == 28 && next > 15) break;
            value |= (uint)(next & 127) << shift;
            if ((next & 128) == 0) return value;
        }
        throw new InvalidDataException("Invalid room frame integer.");
    }

    internal ReadOnlyMemory<byte> Payload()
    {
        var size = Number();
        if (size > bytes.Length - offset) throw new InvalidDataException("Truncated room frame.");
        var data = bytes.AsMemory(offset, (int)size);
        offset += (int)size;
        return data;
    }

    internal static byte[] Frame(int kind, byte[] data)
    {
        using var frame = new MemoryStream(data.Length + 8);
        frame.WriteByte(0); // Hickory Yjs channel
        frame.WriteByte((byte)(kind < 0 ? 1 : 0));
        if (kind >= 0) Number(frame, (uint)kind);
        Payload(frame, data);
        return frame.ToArray();
    }

    internal static void Number(Stream output, uint value)
    {
        while (value >= 128)
        {
            output.WriteByte((byte)((value & 127) | 128));
            value >>= 7;
        }
        output.WriteByte((byte)value);
    }

    internal static void Payload(Stream output, byte[] data)
    {
        Number(output, (uint)data.Length);
        output.Write(data);
    }
}
</winhost:copy>

Publish the focused caret as a relative position. Resolve a peer's position
against the current source at paint time, since awareness may arrive before
the edits it refers to. Presence is separate from authored bytes and native
Undo. Expire quiet peers and retain recent counters so delayed updates cannot
bring back a departed caret.

<winhost:copy id="editor-windows-room-presence">

internal sealed class RoomPresence(uint actor, Func<byte[]?> localCaret,
    Action<IReadOnlyDictionary<uint, byte[]>> publish)
{
    private const string Field = "hickoryRustCaret";
    private const int MaxPeers = 128;
    private const int MaxPayload = 64 * 1024;
    private readonly object gate = new();
    private readonly Dictionary<uint, Peer> peers = new();
    private byte[]? sent;
    private long nextHeartbeat, nextExpiry;
    private int clock;

    private sealed record Peer(uint Counter, long Seen, byte[]? Position);

    internal byte[]? Poll()
    {
        var now = Environment.TickCount64;
        lock (gate)
        {
            if (now >= nextExpiry)
            {
                nextExpiry = now + 1000;
                var changed = false;
                foreach (var (id, peer) in peers.ToArray())
                {
                    if (peer.Position is null && now - peer.Seen >= 60_000) peers.Remove(id);
                    if (peer.Position is not null && now - peer.Seen >= 30_000)
                    {
                        peers[id] = peer with { Position = null };
                        changed = true;
                    }
                }
                if (changed) PublishPositions();
            }

            var next = localCaret();
            if (now < nextHeartbeat && (sent is null ? next is null : next is not null && sent.AsSpan().SequenceEqual(next)))
                return null;
            sent = next;
            nextHeartbeat = now + 15_000;
            return Packet(next, departing: false);
        }
    }

    internal byte[] Depart() => Packet(null, departing: true);

    private byte[] Packet(byte[]? position, bool departing)
    {
        var state = departing ? "null"u8.ToArray() : position is null ? "{}"u8.ToArray() :
            JsonSerializer.SerializeToUtf8Bytes(new Dictionary<string, int[]> { [Field] = position.Select(value => (int)value).ToArray() });
        using var awareness = new MemoryStream();
        RoomWire.Number(awareness, 1);
        RoomWire.Number(awareness, actor);
        RoomWire.Number(awareness, unchecked((uint)Interlocked.Increment(ref clock)));
        RoomWire.Payload(awareness, state);
        return RoomWire.Frame(-1, awareness.ToArray());
    }

    internal void Receive(byte[] data)
    {
        if (data.Length > MaxPayload) return;
        var reader = new RoomWire(data);
        var updates = new List<(uint Id, uint Counter, byte[]? Position, bool Gone)>();
        try
        {
            var count = reader.Number();
            if (count > MaxPeers) return;
            for (var i = 0; i < count; i++)
            {
                var id = reader.Number();
                var counter = reader.Number();
                var json = reader.Payload();
                if (id == actor) continue;
                using var state = JsonDocument.Parse(json);
                var value = state.RootElement;
                var gone = value.ValueKind == JsonValueKind.Null;
                var position = value.ValueKind == JsonValueKind.Object &&
                    value.TryGetProperty(Field, out var caret) ? Position(caret) : null;
                updates.Add((id, counter, position, gone));
            }
            if (reader.More) return;
        }
        catch (InvalidDataException) { return; }
        catch (JsonException) { return; }

        var now = Environment.TickCount64;
        lock (gate)
        {
            var changed = false;
            foreach (var (id, counter, position, gone) in updates)
            {
                if (peers.TryGetValue(id, out var prior))
                {
                    if (counter < prior.Counter || (counter == prior.Counter && !gone)) continue;
                }
                else if (peers.Count >= MaxPeers) continue;
                if (prior?.Position is { } old)
                    changed |= position is null || !old.AsSpan().SequenceEqual(position);
                else changed |= position is not null;
                peers[id] = new Peer(counter, now, position);
            }
            if (changed) PublishPositions();
        }
    }

    private static byte[]? Position(JsonElement value)
    {
        if (value.ValueKind != JsonValueKind.Array || value.GetArrayLength() is < 1 or > 64) return null;
        var position = new byte[value.GetArrayLength()];
        var index = 0;
        foreach (var unit in value.EnumerateArray())
        {
            if (unit.ValueKind != JsonValueKind.Number || !unit.TryGetByte(out position[index])) return null;
            index++;
        }
        return position;
    }

    internal void Reset()
    {
        lock (gate)
        {
            peers.Clear();
            sent = null;
            nextExpiry = nextHeartbeat = 0;
            PublishPositions();
        }
    }

    private void PublishPositions() => publish(peers.Where(pair => pair.Value.Position is not null)
        .ToDictionary(pair => pair.Key, pair => pair.Value.Position!));
}
</winhost:copy>

## Project standalone Markdown blocks in the native viewport

Show readable text as soon as the control mounts. With previews enabled,
retain source separately for each background scan. An older exact scan can
continue while the bounded opening worker starts on the edited source.
Mount complete blocks
from the bounded opening scan first. Those table cells have no write ranges.
The full scan replaces the provisional views, granting edits only against its
exact cell ranges. Check the source and renderer configuration at each
delivery. Only mount blocks whose rows fit in the current viewport. Mount a WinForms grid or an embedder's equation
view over those authored rows. Selection and the Show source action bring the
original text back while leaving the Rust document and its undo history intact.
For an inline formula, use its exact source span as the preview identity. Ask
RichEdit for the glyph positions and mount only when the entire span fits on
one visible row in source order. A wrap seam, clipped span, or reversed glyph
order leaves the literal formula visible. Keep input on the native field.
Build the preview indexes on the reading worker. Look up standalone previews
by authored line and inline formulas by source offset. Translate the first
and last native display rows into source offsets before lookup, so scrolling
through a wrapped source line only submits onscreen continuations for the
exact glyph checks.
Use the scanned cell ranges for edits. Confirm that the exact captured cell
text still occupies that range, and use the scanner's literal-cell rules to
keep an edit from introducing cell separators or inline markup. Commit after
the native grid ends editing so clearing a stale preview cannot interrupt its
event dispatch.

In the native Markdown preview, the column titles represent the first table
row. Start the numbered body at two and let the native header rail paint it
as a single band sized for the largest label.

<winhost:copy id="editor-windows-markdown">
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

</winhost:copy>

Project a bounded set of source rows into the text field. Retain selection
offsets if the reader scrolls the selection out of that window. Load a new
window at the edge of the current one and discard obsolete deferred scroll
requests.
Keep the before-wrap side of a collapsed caret with the selection used for
reflow, history and peer updates. Clipboard, Find and workspace messages use
only the authored range.

<winhost:copy id="editor-windows-scroll">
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

</winhost:copy>

Restore the source selection as native input resumes, or let a pointer choose
a new location. Record accepted edits in the Rust document's coordinates.
The viewport can then replace the RichTextBox contents without discarding
document history or copying the whole file for every edit.

Select All stores the whole authored selection and shows its intersection with
the native window. When clipboard commands or Delete act on that selection,
read the exact source bytes and apply a single guarded replacement. A clipboard
failure leaves the source and the selection intact.
For a local, unwrapped selection, use RichEdit's Paste while the projected
result fits. When it exceeds the limit, normalize to the mounted window's
authored line endings and apply the guarded source edit before RichEdit grows.

<winhost:copy id="editor-windows-commit">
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

</winhost:copy>

Retain a bounded list of local replacements. Before replay, compare the exact
affected source and let Rust check snapshot authority. Advance the history
cursor only after Rust accepts the replacement.

Find captures a bounded match set and keeps the primary range in RichEdit.
Secondary ranges use the same projected coordinates as occurrence marks.
Grouped input plans source edits and their collapsed carets before changing
the buffer. History retains both groups with the exact batch, so replay
restores the secondary ranges as well as the native primary. Deletion reads a
bounded logical row for Unicode grapheme boundaries, including CRLF at a row
join. A pointer selection or IME composition returns ownership to RichEdit.

Columns are logical UTF-16 offsets within each authored row. Resolve both edges
before projecting a rectangle. Clamp at the end of short rows and before any
surrogate pair that straddles the requested offset. When adding an adjacent
caret, keep the desired column in the group so the next longer row can use it.

<winhost:copy id="editor-windows-history">
internal sealed record ReplacementBatch(ReplicaSourceEdit[] Forward, ReplicaSourceEdit[] Inverse)
{
    internal static ReplacementBatch? Prepare(EditorBuffer.Snapshot source, SourceSpan[] ranges, string text,
        CancellationToken cancellation) => Prepare(source, ranges.Select(range => new ReplicaSourceEdit(range.Start, range.End, text)),
            ranges.Length, cancellation);

    internal static ReplacementBatch? Prepare(EditorBuffer.Snapshot source, IReadOnlyList<ReplicaSourceEdit> edits) =>
        Prepare(source, edits, edits.Count, CancellationToken.None);

    private static ReplacementBatch? Prepare(EditorBuffer.Snapshot source, IEnumerable<ReplicaSourceEdit> edits,
        int capacity, CancellationToken cancellation)
    {
        var forward = new List<ReplicaSourceEdit>(capacity);
        var inverse = new List<ReplicaSourceEdit>(capacity);
        var delta = 0L;
        var through = 0L;
        foreach (var edit in edits)
        {
            cancellation.ThrowIfCancellationRequested();
            if (edit.Start < through || edit.End < edit.Start || edit.End > source.Length || edit.Text is null ||
                source.SplitsCrlf(edit.Start) || source.SplitsCrlf(edit.End) ||
                source.Read(new SourceSpan(edit.Start, edit.End)) is not { } original)
                return null;
            through = edit.End;
            if (original == edit.Text) continue;
            var start = edit.Start + delta;
            var end = start + edit.Text.Length;
            forward.Add(edit);
            inverse.Add(new(start, end, original));
            delta = end - edit.End;
        }
        return new(forward.ToArray(), inverse.ToArray());
    }

    internal bool CanPlaceCaret(EditorBuffer.Snapshot source, long at)
    {
        var delta = 0L;
        for (var index = 0; index < Forward.Length; index++)
        {
            var edit = Forward[index];
            var range = Inverse[index];
            if (at <= range.Start) break;
            if (at < range.End)
            {
                var local = (int)(at - range.Start);
                return !char.IsSurrogatePair(edit.Text[local - 1], edit.Text[local]);
            }
            delta = range.End - edit.End;
        }
        var original = at - delta;
        return source.Read(new SourceSpan(original, original)) is not null;
    }

    internal WindowSelection MapSelection(WindowSelection before)
    {
        long Map(long offset)
        {
            var delta = 0L;
            for (var index = 0; index < Forward.Length; index++)
            {
                var edit = Forward[index];
                if (offset <= edit.Start) break;
                if (offset < edit.End) return Inverse[index].End;
                delta = Inverse[index].End - edit.End;
            }
            return offset + delta;
        }
        return before with { Start = Map(before.Start), End = Map(before.End) };
    }
}

internal sealed record SourceSelectionGroup(WindowSelection[] Ranges, int PrimaryIndex, long? GoalColumn = null)
{
    internal const int Limit = 256;
    internal WindowSelection Primary => Ranges[PrimaryIndex];

    internal static SourceSelectionGroup? FromMatches(EditorBuffer.Snapshot source, SourceSpan[] matches, long origin)
    {
        if (matches.Length is 0 or > Limit) return null;
        var through = 0L;
        var primary = -1;
        var ranges = new WindowSelection[matches.Length];
        for (var index = 0; index < matches.Length; index++)
        {
            var span = matches[index];
            if (span.Start < through || span.Start >= span.End || source.SplitsCrlf(span.Start) ||
                source.SplitsCrlf(span.End) || source.Read(span) is null) return null;
            if (primary < 0 && span.End > origin) primary = index;
            through = span.End;
            ranges[index] = span;
        }
        return new(ranges, Math.Max(0, primary));
    }

    internal static SourceSelectionGroup? Rectangle(EditorBuffer.Snapshot source, WindowSelection selection)
    {
        if (source.LineAt(selection.Start) is not long first || source.LineAt(selection.End) is not long last ||
            last <= first || last - first >= Limit || source.Line(first) is not { } firstRow ||
            source.Line(last) is not { } lastRow) return null;
        var left = Math.Min(selection.Start - firstRow.Start, selection.End - lastRow.Start);
        var right = Math.Max(selection.Start - firstRow.Start, selection.End - lastRow.Start);
        var ranges = new WindowSelection[(int)(last - first + 1)];
        for (var index = 0; index < ranges.Length; index++)
        {
            if (OffsetAtColumn(source, first + index, left) is not long start ||
                OffsetAtColumn(source, first + index, right) is not long end) return null;
            ranges[index] = new(start, end);
        }
        return new(ranges, ranges.Length - 1);
    }

    internal SourceSelectionGroup? AddAdjacent(EditorBuffer.Snapshot source, int direction)
    {
        if (direction is not (-1 or 1) || Ranges.Length >= Limit) return null;
        var edge = direction < 0 ? Ranges[0] : Ranges[^1];
        var boundary = direction < 0 ? edge.Start : edge.End;
        if (source.LineAt(boundary) is not long line || source.LineAt(edge.End) is not long head ||
            source.Line(head) is not { } row || (direction < 0 ? line == 0 : line + 1 >= source.Lines)) return null;
        var column = GoalColumn ?? edge.End - row.Start;
        if (OffsetAtColumn(source, line + direction, column) is not long caret) return null;
        var added = new WindowSelection(caret, caret);
        return direction < 0 ? new([added, ..Ranges], 0, column) : new([..Ranges, added], Ranges.Length, column);
    }

    private static long? OffsetAtColumn(EditorBuffer.Snapshot source, long line, long column)
    {
        if (source.Line(line) is not { } row) return null;
        var at = Math.Min(row.Start + column, TextWindow.ContentEnd(source, row));
        return source.LineAt(at).HasValue ? at : at > row.Start ? at - 1 : null;
    }

    internal (ReplacementBatch Batch, SourceSelectionGroup Group)? Prepare(
        EditorBuffer.Snapshot source, string text, int direction)
    {
        var edits = new List<ReplicaSourceEdit>(Ranges.Length);
        var after = new List<WindowSelection>(Ranges.Length);
        var shift = 0L;
        var primary = 0;
        var through = 0L;
        for (var index = 0; index < Ranges.Length; index++)
        {
            var range = Ranges[index].Range;
            if (range.Start == range.End && direction != 0)
            {
                if (Adjacent(source, range.Start, direction) is not { } adjacent) return null;
                range = adjacent;
            }
            if (range.Start < through) return null;
            var replacement = text;
            if (text.Contains('\n') && source.LineAt(range.Start) is long line && source.Line(line) is { } row)
            {
                replacement = text.Replace("\r\n", "\n", StringComparison.Ordinal);
                if (row.End - TextWindow.ContentEnd(source, row) == 2)
                    replacement = replacement.Replace("\n", "\r\n", StringComparison.Ordinal);
            }
            var caret = range.Start + shift + replacement.Length;
            edits.Add(new(range.Start, range.End, replacement));
            through = range.End;
            shift += replacement.Length - (range.End - range.Start);
            if (after.Count == 0 || after[^1].End != caret) after.Add(new(caret, caret));
            if (index == PrimaryIndex) primary = after.Count - 1;
        }
        return ReplacementBatch.Prepare(source, edits) is { } batch ? (batch, new(after.ToArray(), primary)) : null;
    }

    internal SourceSelectionGroup Normalize(EditorBuffer.Snapshot source)
    {
        var ranges = new List<WindowSelection>(Ranges.Length);
        var primary = 0;
        for (var index = 0; index < Ranges.Length; index++)
        {
            var caret = Ranges[index].End;
            if (source.SplitsCrlf(caret)) caret++;
            if (ranges.Count == 0 || ranges[^1].End != caret) ranges.Add(new(caret, caret));
            if (index == PrimaryIndex) primary = ranges.Count - 1;
        }
        return new(ranges.ToArray(), primary);
    }

    private static SourceSpan? Adjacent(EditorBuffer.Snapshot source, long caret, int direction)
    {
        if (direction < 0 ? caret == 0 : caret == source.Length) return new(caret, caret);
        if (source.LineAt(caret) is not long line || source.Line(line) is not { } row) return null;
        if (direction < 0 && row.Start == caret)
        {
            if (source.Line(line - 1) is not { } previous) return null;
            row = previous;
        }
        if (row.End - row.Start > 65_536 || source.Read(row) is not { } text) return null;
        var boundaries = System.Globalization.StringInfo.ParseCombiningCharacters(text);
        var offset = (int)(caret - row.Start);
        var boundary = Array.BinarySearch(boundaries, offset);
        var edge = boundary < 0 ? ~boundary - (direction < 0 ? 1 : 0) : boundary + direction;
        if (edge < 0 || edge > boundaries.Length) return null;
        var other = row.Start + (edge == boundaries.Length ? text.Length : boundaries[edge]);
        return new(Math.Min(caret, other), Math.Max(caret, other));
    }
}

internal sealed class EditHistory
{
    private const int Capacity = 256;
    private sealed record Entry(long At, string Removed, string Inserted, WindowSelection Before, WindowSelection After,
        ReplacementBatch? Batch = null, LinkedState? LinkedBefore = null, LinkedState? LinkedAfter = null,
        SourceSelectionGroup? GroupBefore = null, SourceSelectionGroup? GroupAfter = null);
    private readonly List<Entry> entries = [];
    private int position;

    internal bool Available(bool undo) => undo ? position > 0 : position < entries.Count;

    internal void Clear()
    {
        entries.Clear();
        position = 0;
    }

    internal void Record(long at, string removed, string inserted, WindowSelection before, WindowSelection after) =>
        Record(new Entry(at, removed, inserted, before, after));

    internal void Record(ReplacementBatch batch, WindowSelection before, WindowSelection after,
                         LinkedState? linkedBefore = null, LinkedState? linkedAfter = null,
                         SourceSelectionGroup? groupBefore = null, SourceSelectionGroup? groupAfter = null) =>
        Record(new Entry(0, "", "", before, after, batch, linkedBefore, linkedAfter, groupBefore, groupAfter));

    private void Record(Entry entry)
    {
        entries.RemoveRange(position, entries.Count - position);
        entries.Add(entry);
        if (entries.Count > Capacity) entries.RemoveAt(0);
        position = entries.Count;
    }

    internal bool Replay(EditorBuffer buffer, EditorBuffer.Snapshot source, bool undo, out WindowSelection selected) =>
        Replay(buffer, source, undo, out selected, out _);

    internal bool Replay(EditorBuffer buffer, EditorBuffer.Snapshot source, bool undo,
                         out WindowSelection selected, out (SourceSpan Range, string Text, ReplicaSourceEdit[]? Batch) edit) =>
        Replay(buffer, source, undo, out selected, out edit, out _, out _);

    internal bool Replay(EditorBuffer buffer, EditorBuffer.Snapshot source, bool undo,
                         out WindowSelection selected, out (SourceSpan Range, string Text, ReplicaSourceEdit[]? Batch) edit,
                         out LinkedState? linked, out SourceSelectionGroup? group)
    {
        selected = default;
        edit = default;
        linked = null;
        group = null;
        if (!Available(undo)) return false;
        var entry = entries[undo ? position - 1 : position];
        if (entry.Batch is { } batch)
        {
            var writes = undo ? batch.Inverse : batch.Forward;
            var originals = undo ? batch.Forward : batch.Inverse;
            for (var index = 0; index < writes.Length; index++)
            {
                var span = new SourceSpan(writes[index].Start, writes[index].End);
                if (source.Read(span) != originals[index].Text) return false;
            }
            var restored = undo ? entry.LinkedBefore : entry.LinkedAfter;
            if (!buffer.ReplaceMany(source, writes, out _, restored)) return false;
            position += undo ? -1 : 1;
            selected = undo ? entry.Before : entry.After;
            edit = (default, "", writes);
            linked = restored;
            group = undo ? entry.GroupBefore : entry.GroupAfter;
            return true;
        }
        var expected = undo ? entry.Inserted : entry.Removed;
        var range = new SourceSpan(entry.At, entry.At + expected.Length);
        var replacement = undo ? entry.Removed : entry.Inserted;
        if (!string.Equals(source.Read(range), expected, StringComparison.Ordinal) || !buffer.Replace(source, range, replacement))
            return false;
        position += undo ? -1 : 1;
        selected = undo ? entry.Before : entry.After;
        edit = (range, replacement, null);
        return true;
    }
}
</winhost:copy>

Observe native scroll position and input at the control's message boundary.
Route history commands and availability queries to the source history. Other
input remains native after recording a selection or restoring a parked window.
If a committed keyboard character replaces a selection that extends beyond
the mounted window, dispatch the key event and replace the full source span
as one guarded edit. Buffer a high surrogate until the low surrogate arrives
for that same snapshot and selection.

On a composition start message, retain the source selection for both plain
and wrapped documents. RichEdit owns the candidate text until composition
ends. Suppress host document commands during the candidate and map its final
text back to the original source window in one transaction.

Keep the source range's sorted endpoints for edit bounds and separately
retain its anchor and active end. Read that direction from RichEdit's
Text Object Model so it follows native Shift+Arrow and pointer selection.
When projecting the selected range or reapplying semantic colours, restore
the same active end. Reviewed line commands and native history can then
return a backward selection with the original gesture intact.

<winhost:copy id="editor-windows-native-input">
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
</winhost:copy>

## Build the library and check what each fixture can observe

Use a WinForms library target for the control and a separate application for
the interactive comparison. The Rust library must match the .NET process
architecture.

WebView2 gives Windows hosts an optional packaged renderer. Map only the
packaged equation directory to a private origin and deny cross-origin access.
Allow one top-level navigation to the local preview page. Pass the equation
to its renderer as JSON data after loading. Keep authored rows visible until
KaTeX succeeds, and restore those rows if the renderer process stops.

<winhost:copy id="editor-windows-katex-host">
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
</winhost:copy>

Keep the KaTeX page local and disable trusted commands so the formula can
produce math without granting links, HTML commands or network access.
Scale the typeset box to the space already occupied by the authored rows.

<winhost:copy id="editor-windows-katex-page">
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'self' 'nonce-hickory-equation'; style-src 'self' 'unsafe-inline'; font-src 'self'; base-uri 'none'; form-action 'none'">
<link rel="stylesheet" href="katex.min.css">
<style>
  html { color-scheme: light dark; color: CanvasText; background: Canvas; }
  body { margin: 0; overflow: hidden; width: 100vw; height: 100vh; display: flex; align-items: center; justify-content: center; font: 15px system-ui; }
  #formula { width: max-content; flex: none; }
  .katex-display { margin: 0; }
</style>
<title>Equation</title>
</head>
<body>
<div id="formula"></div>
<script src="katex.min.js"></script>
<script nonce="hickory-equation">
  const output = document.getElementById('formula');
  function fit() {
    const scale = Math.min(1, innerWidth / Math.max(1, output.offsetWidth), innerHeight / Math.max(1, output.offsetHeight));
    output.style.transform = 'scale(' + scale + ')';
  }
  globalThis.renderEquation = (formula, displayMode = true) => {
    if (typeof formula !== 'string' || formula.length > 4000 || !globalThis.katex) return false;
    try {
      katex.render(formula, output, { displayMode: displayMode === true, trust: false, maxExpand: 1000 });
    } catch {
      output.replaceChildren();
      return false;
    }
    fit();
    document.fonts.ready.then(fit);
    return true;
  };
  addEventListener('resize', fit);
</script>
</body>
</html>
</winhost:copy>

<winhost:copy id="editor-windows-library-project">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0-windows</TargetFramework>
    <UseWindowsForms>true</UseWindowsForms>
    <EnableWindowsTargeting>true</EnableWindowsTargeting>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <PropertyGroup Condition="'$(HickEditorWebView2)' == 'true'">
    <DefineConstants>$(DefineConstants);HICK_EDITOR_WEBVIEW2</DefineConstants>
    <KatexPackage Condition="'$(KatexPackage)' == ''">$(MSBuildThisFileDirectory)../../../../../apps/web/node_modules/katex</KatexPackage>
    <KatexAssets>$(KatexPackage)/dist</KatexAssets>
  </PropertyGroup>
  <ItemGroup Condition="'$(HickEditorWebView2)' == 'true'">
    <PackageReference Include="Microsoft.Web.WebView2" Version="1.0.4370.26" />
    <Content Include="equation-preview.html" TargetPath="HickoryEquation/equation-preview.html"
             CopyToOutputDirectory="PreserveNewest" CopyToPublishDirectory="PreserveNewest" />
    <Content Include="$(KatexAssets)/katex.min.js;$(KatexAssets)/katex.min.css"
             Link="HickoryEquation/%(Filename)%(Extension)"
             CopyToOutputDirectory="PreserveNewest" CopyToPublishDirectory="PreserveNewest" />
    <Content Include="$(KatexPackage)/LICENSE" Link="HickoryEquation/LICENSE-KaTeX"
             CopyToOutputDirectory="PreserveNewest" CopyToPublishDirectory="PreserveNewest" />
    <Content Include="$(KatexAssets)/fonts/**/*.woff2"
             Link="HickoryEquation/fonts/%(RecursiveDir)%(Filename)%(Extension)"
             CopyToOutputDirectory="PreserveNewest" CopyToPublishDirectory="PreserveNewest" />
  </ItemGroup>
  <Target Name="UseWinFormsWebView" BeforeTargets="ResolveAssemblyReferences" Condition="'$(HickEditorWebView2)' == 'true'">
    <Error Condition="!Exists('$(KatexAssets)/katex.min.js') Or !Exists('$(KatexAssets)/fonts/KaTeX_Main-Regular.woff2') Or !Exists('$(KatexPackage)/LICENSE')"
           Text="Run npm --prefix apps/web ci to install the locked KaTeX package before building equation previews." />
    <ItemGroup>
      <Reference Remove="@(Reference)" Condition="'%(Reference.Filename)' == 'Microsoft.Web.WebView2.Wpf'" />
    </ItemGroup>
  </Target>
</Project>
</winhost:copy>

The interactive comparison accepts the Rust DLL path at build time and
copies it beside the executable.

<winhost:copy id="editor-windows-replay-project">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0-windows</TargetFramework>
    <OutputType>WinExe</OutputType>
    <UseWindowsForms>true</UseWindowsForms>
    <EnableWindowsTargeting>true</EnableWindowsTargeting>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <PropertyGroup Condition="'$(HickEditorWebView2)' == 'true'">
    <DefineConstants>$(DefineConstants);HICK_EDITOR_WEBVIEW2</DefineConstants>
  </PropertyGroup>
  <ItemGroup>
    <ProjectReference Include="../control/Hickory.Editor.WinForms.csproj"/>
    <None Include="$(HickEditorNative)" Link="hick_editor.dll"
          CopyToOutputDirectory="PreserveNewest" Condition="'$(HickEditorNative)' != ''"/>
  </ItemGroup>
  <Target Name="UseWinFormsWebView" BeforeTargets="ResolveAssemblyReferences" Condition="'$(HickEditorWebView2)' == 'true'">
    <ItemGroup>
      <Reference Remove="@(Reference)" Condition="'%(Reference.Filename)' == 'Microsoft.Web.WebView2.Wpf'" />
    </ItemGroup>
  </Target>
</Project>
</winhost:copy>

Replay the same native key sequence through both surfaces. Compare
selection offsets, text and images taken from the foreground Windows
viewport.

Build the Rust library with `ffi,markdown` for rich previews. Call
`ConfigureMarkdownPreviews(true, renderEquation)` from the UI thread to use
the native table grid and optionally supply an equation control factory. The
grid edits literal cell values with document Undo. Show source exposes the
surrounding markup and cells with inline formatting. Run the verifier with
`--markdown-only` to check viewport mounting and exact source reveal on Windows.
Use the same argument with the model project to check the Rust-to-.NET index
and line ranges without WinForms. Both verifiers accept
`--opening-markdown-only BLAZOR_README` to check that the opening table
withholds write ranges and the full index gives the current source its
editable cells. The WinForms replay also edits while the full scan is pending.

Install the locked KaTeX package with `npm --prefix apps/web ci` if needed.
Build with `-p:HickEditorWebView2=true` and pass
`KatexEquationPreview.CreateFactory()` as the equation factory. The build
copies the script, style sheet, WOFF2 fonts and license into `HickoryEquation`.
Run the verifier with `--katex-only` on Windows with
the WebView2 Runtime installed to exercise the bundled renderer.
The native Find replay checks that one replacement action delivers one
workspace revision, that mouse or keyboard focus can return to the editor,
and that the native Undo and Redo shortcuts deliver the exact sparse edits.
Run the stock RichTextBox comparison by itself with
--native-parity-only NEW_OUTPUT_DIRECTORY on an interactive Windows desktop.
It records keyboard edits, hover over authored text, and a drag selection.
The trace compares the cursor and pointer hit with the stock control, checks
the source behind the projected selection, and compares the viewport images.

Use the workload profile separately from the small parity replay. Each
process mounts one stock RichTextBox or one bounded Rust editor, reports the
same source hash, and uses the same seek, input, scroll and resize sequence.

<winhost:copy id="editor-windows-replay">
using System.Diagnostics;
using System.Drawing.Imaging;
using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Hickory.Editor;

internal static class Verify
{
    private record State(string Text, int Selection, int SelectedUnits,
                          int SelectionX, int SelectionY, int? PointerOffset = null, bool? IBeam = null);

    [STAThread]
    private static int Main(string[] args)
    {
        try
        {
            if (args is ["--measure", var fixture, var workload, var backend, var output])
            {
                ApplicationConfiguration.Initialize();
                MeasureWorkload(fixture, workload, backend, output);
                return 0;
            }
            if (args is ["--room-preview", var endpoint])
            {
                ApplicationConfiguration.Initialize();
                SavedRoomPreview(new Uri(endpoint));
                return 0;
            }
            if (args is ["--room-reconnect", var room, var roomCapture])
            {
                PrepareCapture(roomCapture);
                ApplicationConfiguration.Initialize();
                LiveRoomReconnect(new Uri(room), roomCapture);
                return 0;
            }
            if (args.SequenceEqual(["--replicas-only"]))
            {
                ApplicationConfiguration.Initialize();
                ReplicaHistory(SoftWrap.Off);
                ReplicaHistory(SoftWrap.Prose);
                return 0;
            }
#if HICK_EDITOR_WEBVIEW2
            if (args.SequenceEqual(["--katex-only"]))
            {
                ApplicationConfiguration.Initialize();
                KaTexPreview();
                return 0;
            }
#endif
            if (args is ["--opening-markdown-only", var markdownFixture])
            {
                ApplicationConfiguration.Initialize();
                OpeningMarkdownReplay(markdownFixture);
                return 0;
            }
            if (args.SequenceEqual(["--markdown-only"]))
            {
                ApplicationConfiguration.Initialize();
                MarkdownPreviews();
                InlineMarkdownPreviews();
                WrappedInlineMarkdownPreviews();
                return 0;
            }
            if (args is ["--wrap-only", var readme])
            {
                ApplicationConfiguration.Initialize();
                BalancedWrapping(readme);
                return 0;
            }
            if (args is ["--code-context-only"])
            {
                ApplicationConfiguration.Initialize();
                ContextualCodeWrapping();
                return 0;
            }
            if (args is ["--source-multiple-selections-only"])
            {
                ApplicationConfiguration.Initialize();
                SourceMultipleSelections();
                return 0;
            }
            if (args is ["--find-only", var findFixture])
            {
                ApplicationConfiguration.Initialize();
                FindReplay(findFixture);
                return 0;
            }
            if (args is ["--large-paste-only"])
            {
                ApplicationConfiguration.Initialize();
                LargePaste();
                return 0;
            }
            if (args is ["--composition-only"])
            {
                ApplicationConfiguration.Initialize();
                CompositionReplay();
                return 0;
            }
            if (args is ["--workspace-source-only"])
            {
                ApplicationConfiguration.Initialize();
                WorkspaceSource();
                return 0;
            }
            if (args is ["--native-parity-only", var capture])
            {
                PrepareCapture(capture);
                ApplicationConfiguration.Initialize();
                Replay(capture);
                return 0;
            }
            if (args.Length != 2)
                throw new ArgumentException("Usage: Verify BLAZOR_README NEW_OUTPUT_DIRECTORY");
            PrepareCapture(args[1]);
            ApplicationConfiguration.Initialize();
            Replay(args[1]);
            CheckWindowsLineEndings();
            WholeDocumentSelection();
            OversizedLine(args[1]);
            LargeFile(args[0], args[1]);
            return 0;
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine(exception);
            return 1;
        }
    }

    private static void PrepareCapture(string path)
    {
        if (Directory.Exists(path))
            throw new ArgumentException("Use a fresh capture directory.");
        Directory.CreateDirectory(path);
    }

    private static void SourceMultipleSelections()
    {
        const string source = "# 🐝\r\ncall(alpha, alpha)\r\n";
        var first = (long)source.IndexOf("alpha", StringComparison.Ordinal);
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var input = Input(editor);
        using var form = Mount(editor, input);
        var edits = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += edits.Add;
        editor.OpenFind();
        var panel = editor.Controls["source-find-panel"]!;
        ((TextBox)panel.Controls["source-find-query"]!).Text = "alpha";
        ((Button)panel.Controls["source-find-select-matches"]!).PerformClick();
        Require(Until(() => !panel.Visible && input.Focused && editor.SourceSelection == (first, 5L)),
            "Find did not activate the first of two source selections.");
        SendKeys.SendWait("x");
        Require(Until(() => edits.Count == 1) && edits[0].Batch?.Count == 2 &&
            editor.ReadSourceLine(1) == "call(x, x)\r\n" && editor.SourceSelection == (first + 1, 0L),
            "Typing did not deliver one two-range source batch.");
        input.Undo();
        Require(editor.ReadSourceLine(1) == "call(alpha, alpha)\r\n" && editor.SourceSelection == (first, 5L),
            "Undo did not restore exact source and its primary selection.");
        input.Redo();
        Clipboard.SetText("🧪", TextDataFormat.UnicodeText);
        input.Paste();
        Require(editor.ReadSourceLine(1) == "call(x🧪, x🧪)\r\n",
            "Redo did not restore both paste destinations.");
        SendKeys.SendWait("{BACKSPACE}");
        Require(editor.ReadSourceLine(1) == "call(x, x)\r\n", "Backspace did not remove two complete graphemes.");
        input.Undo();
        SendKeys.SendWait("{ESC}");
        SendKeys.SendWait("z");
        Require(editor.ReadSourceLine(1) == "call(x🧪z, x🧪)\r\n", "Escape left the second caret active.");
        Require(editor.RevealWorkspaceSelection(editor.WorkspaceRevision, first, first + 1, null) &&
            !editor.SelectSourceRectangle(), "A single-row selection was accepted as a rectangle.");
        Require(editor.RevealWorkspaceSelection(editor.WorkspaceRevision, 0, first + 1, null) &&
            editor.SelectSourceRectangle() && editor.SourceSelection == (6L, first - 5),
            "RichEdit did not accept the cross-row column selection.");
        Require(editor.RevealSourceOffset(2) && editor.AddSourceCursor(1), "RichEdit could not add a caret below.");
        SendKeys.SendWait("Q");
        Require(editor.ReadSourceLine(0) == "# Q🐝\r\n" &&
            editor.ReadSourceLine(1)?.StartsWith("caQll(", StringComparison.Ordinal) == true,
            "RichEdit did not type at the two row-aligned carets.");
        Console.WriteLine("Verified WinForms Find selections, grouped RichEdit input, column and adjacent carets, and exact history.");

        static bool Until(Func<bool> ready)
        {
            var timer = Stopwatch.StartNew();
            while (!ready() && timer.ElapsedMilliseconds < 5000)
            {
                Application.DoEvents();
                Thread.Sleep(10);
            }
            return ready();
        }
    }

    private static void FindReplay(string readme)
    {
        const string marker = "🐝Marker";
        var document = new string('x', 65_534) + marker + "\r\n"
            + string.Concat(Enumerable.Repeat(File.ReadAllText(readme), 128)) + "🐝marker\r\n";
        using var window = new Form { ClientSize = new Size(680, 280) };
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(document)) { Dock = DockStyle.Fill };
        window.Controls.Add(editor);
        window.Show();
        window.Activate();
        var text = editor.Controls.OfType<RichTextBox>().Single();
        text.Focus();
        Application.DoEvents();
        var bounds = text.Bounds;
        SendKeys.SendWait("^f");
        Application.DoEvents();
        var panel = editor.Controls["source-find-panel"] ?? throw new InvalidOperationException("Find panel is missing.");
        var query = (TextBox)panel.Controls["source-find-query"]!;
        var replacement = (TextBox)panel.Controls["source-find-replacement"]!;
        var replace = panel.Controls.OfType<Button>().Single(button => button.Text == "Replace");
        Require(panel.Visible && query.Focused && text.Bounds == bounds, "Find disturbed the mounted editor.");
        query.Text = marker;
        var tail = document.Length - marker.Length - 2;

        void WaitUntil(Func<bool> condition, string failure)
        {
            var deadline = Stopwatch.StartNew();
            while (!condition() && deadline.ElapsedMilliseconds < 5000)
            {
                Application.DoEvents();
                Thread.Sleep(10);
            }
            Require(condition(), failure);
        }

        SendKeys.SendWait("{ENTER}");
        WaitUntil(() => editor.SourceSelection == (65_534, marker.Length), "Find missed the window boundary.");
        SendKeys.SendWait("{F3}");
        WaitUntil(() => editor.SourceSelection == (tail, marker.Length), "Find Next missed the distant match.");
        editor.ReadOnly = true;
        Require(!replace.Enabled, "Read-only source allows replacement.");
        editor.ReadOnly = false;
        replacement.Text = "é replaced";
        replace.PerformClick();
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("é replaced\r\n", StringComparison.Ordinal) == true,
            "Replace did not preserve the authored line ending.");
        query.Focus();
        SendKeys.SendWait("{ESC}");
        Require(!panel.Visible && text.Focused, "Closing Find did not restore editor focus.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("🐝marker\r\n", StringComparison.Ordinal) == true,
            "Undo did not restore the source match.");
        Application.DoEvents();
        var changes = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += changes.Add;
        var baseline = editor.WorkspaceRevision;
        var originalSelection = editor.SourceSelection;
        editor.OpenFind();
        var replaceAll = panel.Controls.OfType<Button>().Single(button => button.Text == "Replace all");
        editor.ReadOnly = true;
        Require(!replaceAll.Enabled, "Read-only source allowed Replace All.");
        editor.ReadOnly = false;
        replacement.Text = "\uFEFFé all";
        replaceAll.PerformClick();
        WaitUntil(() => changes.Count == 1, "Replace All did not deliver one workspace batch.");
        Require(changes[0].BaseRevision == baseline && changes[0].Batch is [var first, var last] &&
            first.Start == 65_534 && last.Start == tail && first.Text == replacement.Text && last.Text == replacement.Text,
            "Replace All delivered the wrong offsets or consumed more than one workspace revision.");
        Require(editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("\uFEFFé all\r\n", StringComparison.Ordinal) == true,
            "Replace All changed the authored line ending or the leading U+FEFF.");
        query.Focus();
        SendKeys.SendWait("{ESC}");
        SendKeys.SendWait("^z");
        WaitUntil(() => changes.Count == 2, "Native Undo did not deliver the inverse batch.");
        Require(changes[1].BaseRevision == baseline + 1 && changes[1].Batch?.Count == 2 &&
            editor.SourceSelection == originalSelection && !text.CanUndo &&
            editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("🐝marker\r\n", StringComparison.Ordinal) == true,
            "A single native Undo did not restore the document and selection.");
        SendKeys.SendWait("^y");
        WaitUntil(() => changes.Count == 3, "Native Redo did not deliver the original batch.");
        Require(changes[2].BaseRevision == baseline + 2 && changes[2].Batch?.SequenceEqual(changes[0].Batch!) == true &&
            editor.ReadSourceLine(editor.SourceLineCount - 2)?.EndsWith("\uFEFFé all\r\n", StringComparison.Ordinal) == true,
            "Native Redo changed the batch or the authored line ending.");
    }

#if HICK_EDITOR_WEBVIEW2
    private static void KaTexPreview()
    {
        const string source = "Opening\r\n\r\n$$\r\nx^2 + y^2\r\n$$\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(560, 320) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);
        editor.ConfigureMarkdownPreviews(true, KatexEquationPreview.CreateFactory());
        Require(field.Text.Contains("x^2 + y^2") && !field.Controls.ContainsKey("markdown-2"),
            "The packaged renderer blocked initial source.");
        var watch = Stopwatch.StartNew();
        while (field.Controls["markdown-2"] is not { Visible: true } && watch.ElapsedMilliseconds < 15000)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls["markdown-2"] is { Visible: true }, "The packaged KaTeX view did not render.");
        Require(editor.RevealSourceOffset(source.IndexOf("x^2", StringComparison.Ordinal)) &&
            editor.ReadSourceLine(3) == "x^2 + y^2\r\n" && !field.Controls.ContainsKey("markdown-2"),
            "Revealing an equation did not expose exact source.");
        Console.WriteLine("Rendered a packaged WinForms KaTeX preview through WebView2.");
    }
#endif

    private static void InlineMarkdownPreviews()
    {
        const string source = "Opening 😀\r\n\r\nAround $x^2$ and $y_1$ remains.\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        var first = source.IndexOf("$x^2$", StringComparison.Ordinal);
        var second = source.IndexOf("$y_1$", StringComparison.Ordinal);
        var firstName = $"markdown-inline-{first}";
        var secondName = $"markdown-inline-{second}";
        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: formula => new Label { Text = formula });
        Require(field.Text.Contains("$x^2$ and $y_1$"), "The inline index blocked the source text.");
        var watch = Stopwatch.StartNew();
        while ((!field.Controls.ContainsKey(firstName) || !field.Controls.ContainsKey(secondName)) &&
               watch.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls[firstName] is Label { Text: "x^2", Enabled: false } left &&
                field.Controls[secondName] is Label { Text: "y_1" } right && left.Right < right.Left,
            "Two inline formulas on one native row lost their independent source bounds.");
        Require(editor.RevealSourceOffset(first + 1) && !field.Controls.ContainsKey(firstName) &&
                field.Controls.ContainsKey(secondName) && editor.ReadSourceLine(2) == "Around $x^2$ and $y_1$ remains.\r\n",
            "Revealing one inline formula changed its neighbor or the exact source.");
    }

    private static void WrappedInlineMarkdownPreviews()
    {
        const string head = "Lead $early$ ";
        var source = head + string.Concat(Enumerable.Repeat("aa bb cc dddd eeeeee ", 60)) + " $late$ \r\nlast 😀";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var font = new Font(FontFamily.GenericMonospace, 12);
        field.Font = font;
        using var form = Mount(editor, field);
        form.ClientSize = new Size(300, 145);
        Require(editor.SetSoftWrap(SoftWrap.Prose) && editor.RevealSourceOffset(0), "Could not open wrapped prose.");
        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: formula => new Label { Text = formula });

        bool Visible(string formula)
        {
            var name = $"markdown-inline-{source.IndexOf($"${formula}$", StringComparison.Ordinal)}";
            return field.Controls[name] is Label { Visible: true };
        }
        bool Until(Func<bool> ready)
        {
            var timeout = Stopwatch.StartNew();
            while (!ready() && timeout.ElapsedMilliseconds < 4500)
            {
                Application.DoEvents();
                Thread.Sleep(2);
            }
            return ready();
        }

        Require(Until(() => Visible("early")) && !Visible("late"), "The opening continuation lost its formula.");
        Require(editor.RevealSourceOffset(source.Length) && Until(() => Visible("late")) && !Visible("early"),
            "Scrolling within the same authored line exposed the wrong formula.");
        Require(editor.ReadSourceLine(0) == source[..(source.IndexOf('\n') + 1)],
            "Displaying a continuation changed its authored source or CRLF.");
    }

    private static void OpeningMarkdownReplay(string fixture)
    {
        const string opening = "Start 😀 $x^2$\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\n";
        var source = opening + string.Concat(Enumerable.Repeat(File.ReadAllText(fixture), 128));
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(650, 360) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);

        static bool Until(Func<bool> ready)
        {
            var timeout = Stopwatch.StartNew();
            while (!ready() && timeout.ElapsedMilliseconds < 15_000)
            {
                Application.DoEvents();
                Thread.Sleep(2);
            }
            return ready();
        }

        editor.ConfigureMarkdownPreviews(true, renderInlineEquation: tex => new Label { Text = tex });
        Require(field.Text.Contains("| City | Count |") && !field.Controls.ContainsKey("markdown-opening-2"),
            "The opening scan blocked readable native text.");
        Require(Until(() => field.Controls["markdown-opening-2"] is DataGridView { Visible: true }) &&
            !field.Controls.ContainsKey("markdown-2"), "The opening table did not precede the full index.");
        var openingOffset = opening.IndexOf("$x^2$", StringComparison.Ordinal);
        Require(field.Controls[$"markdown-opening-inline-{openingOffset}"] is Label { Text: "x^2", Visible: true },
            "The opening equation was not placed against the authored span.");
        var preview = (DataGridView)field.Controls["markdown-opening-2"]!;
        var provisional = preview.Rows[0].Cells[1];
        preview.CurrentCell = provisional;
        Require(provisional.ReadOnly && !preview.BeginEdit(false), "The provisional table exposed a writable cell.");

        Require(editor.RevealSourceOffset(opening.IndexOf("City", StringComparison.Ordinal)),
            "Could not reveal the opening heading.");
        field.SelectedText = "New ";
        Require(Until(() => editor.ReadSourceLine(2) == "| New City | Count |\r\n") && editor.RevealSourceOffset(0),
            "The pending scan blocked native input.");
        Require(preview.IsDisposed, "An obsolete opening preview survived the source edit.");
        var selection = editor.SourceSelection;
        var origin = field.GetPositionFromCharIndex(0);
        Require(Until(() => field.Controls["markdown-opening-2"] is DataGridView { Visible: true } current &&
            current.Columns[0].HeaderText == "New City"), "The opening scan did not show the edited heading.");
        Require(Until(() => field.Controls["markdown-2"] is DataGridView { Visible: true }),
            "The updated source never received its exact table.");
        Require(editor.SourceSelection == selection && field.GetPositionFromCharIndex(0) == origin,
            "Upgrading the table moved the native selection or viewport.");

        var table = (DataGridView)field.Controls["markdown-2"]!;
        table.CurrentCell = table.Rows[0].Cells[1];
        Require(!table.CurrentCell.ReadOnly && table.BeginEdit(false), "The full index did not enable the current cell.");
        var edit = (TextBox)table.EditingControl!;
        edit.Text = "27";
        Require(table.EndEdit() && Until(() => editor.ReadSourceLine(4) == "| Oslo | 27 |\r\n"),
            "The table edit did not reach the current source.");
        field.Undo();
        Require(editor.ReadSourceLine(4) == "| Oslo | 3 |\r\n", "Undo did not restore the exact cell.");
        Console.WriteLine("WinForms opened a large Markdown preview, retired it on typing, and upgraded to editable cells.");
    }

    private static void MarkdownPreviews()
    {
        const string opening = "Start 😀\r\n\r\n| Name | Count |\r\n| --- | --- |\r\n| Oslo | **2** |\r\n\r\n$$\r\nx^2\r\n$$\r\n";
        var source = opening + string.Concat(Enumerable.Repeat("filler\r\n", 200)) + "\r\n$$z^2$$\r\n";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source)) { Dock = DockStyle.Fill };
        using var form = new Form { ClientSize = new Size(560, 320) };
        form.Controls.Add(editor);
        form.Show();
        var field = Input(editor);
        editor.ConfigureMarkdownPreviews(true, formula => new Label { Text = formula });
        Require(field.Text.Contains("x^2") && !field.Controls.ContainsKey("markdown-2"),
            "Source should be available before preview installation.");
        var timer = Stopwatch.StartNew();
        while (!field.Controls.ContainsKey("markdown-6") && timer.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        var table = field.Controls["markdown-2"] as DataGridView;
        Require(table?.Rows[0].Cells[0].Value is "Oslo", "The native grid did not render the discovered table.");
        Require(field.Controls["markdown-6"] is Label { Text: "x^2" } && !field.Controls.OfType<Label>().Any(label => label.Text == "z^2"),
            "Only a visible display equation should mount.");
        var selection = editor.SourceSelection;
        table!.CurrentCell = table.Rows[0].Cells[0];
        Require(table.Rows[0].Cells[1].ReadOnly, "Cells with inline formatting must stay editable through source.");
        form.Activate();
        table.Focus();
        Require(table.BeginEdit(false), "A literal data cell must be editable.");
        var edit = table.EditingControl as TextBox ?? throw new InvalidOperationException("Native cell editor did not mount.");
        edit.Text = "Lyon | France";
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(table.IsCurrentCellInEditMode && editor.ReadSourceLine(4) == "| Oslo | **2** |\r\n",
            "A cell separator changed the source.");
        edit.Text = "Lyon 🦔";
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(4) == "| Lyon 🦔 | **2** |\r\n" && editor.SourceSelection == selection,
            "A grid edit did not preserve the rest of the source and its selection.");
        field.Undo();
        Require(editor.ReadSourceLine(4) == "| Oslo | **2** |\r\n", "Document Undo skipped the table edit.");
        timer.Restart();
        while (!field.Controls.ContainsKey("markdown-6") && timer.ElapsedMilliseconds < 4500)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(field.Controls.ContainsKey("markdown-6"), "Preview did not reindex after Undo.");
        Require(editor.RevealSourceOffset(opening.IndexOf("x^2", StringComparison.Ordinal)) &&
            !field.Controls.ContainsKey("markdown-6") && editor.ReadSourceLine(7) == "x^2\r\n",
            "Entering the preview did not expose the exact source.");
        editor.ConfigureMarkdownPreviews(false);
        Require(!field.Controls.OfType<DataGridView>().Any(), "Disabling previews kept an obsolete grid.");
        Console.WriteLine("Mounted Markdown tables and equations from a Rust snapshot in WinForms.");
    }

    private static void Replay(string destination)
    {
        const string source = "one café 😀\nsecond line\n";
        string[] keys = ["", "x", "{LEFT}", "+{RIGHT}", "{BACKSPACE}", "{ENTER}"];
        using var reference = new RichTextBox()
        {
            Dock = DockStyle.Fill, Multiline = true, WordWrap = false,
            DetectUrls = false, AcceptsTab = true, HideSelection = false,
            ScrollBars = RichTextBoxScrollBars.Horizontal, Text = source,
        };
        var expected = CaptureReplay(reference, reference, keys, "native", destination);

        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        var actual = CaptureReplay(editor, field, keys, "rust", destination);
        Require(expected.SequenceEqual(actual), "The WinForms text, selection geometry or pointer trace differed.");
        Require(actual[^1].Text == "one\n café 😀\nsecond line\n", "The native key replay missed a step.");
        Require(editor.ReadSourceLine(0) == "one\n", "The Rust snapshot missed the Return edit.");
        Require(actual[^2].IBeam == true && actual[^2].PointerOffset is int hit &&
            actual[^2].Text.AsSpan(hit).StartsWith("econd", StringComparison.Ordinal),
            "Hover did not use the native text cursor and hit the requested glyph.");
        Require(actual[^1].Text.Substring(actual[^1].Selection, actual[^1].SelectedUnits) == "econd"
            && editor.SourceSelection == ((long)actual[^1].Selection, (long)actual[^1].SelectedUnits),
            "The native drag did not select the expected authored text.");
        for (var i = 0; i < expected.Count; i++)
        {
            var native = File.ReadAllBytes(Path.Combine(destination, $"native-{i}.png"));
            var rust = File.ReadAllBytes(Path.Combine(destination, $"rust-{i}.png"));
            Require(native.AsSpan().SequenceEqual(rust), $"The WinForms images differ at step {i}.");
        }
        File.WriteAllText(Path.Combine(destination, "trace.json"), JsonSerializer.Serialize(new
        {
            Native = expected, Rust = actual,
        }));
        Console.WriteLine($"Matched {actual.Count} native WinForms text, selection, pointer and pixel states.");
    }

    private static List<State> CaptureReplay(Control surface, RichTextBox field, string[] keys,
                                              string name, string destination)
    {
        using var form = Mount(surface, field);
        field.Select(3, 0);
        var states = new List<State>();
        void Record(int? pointerOffset = null, bool? iBeam = null)
        {
            Application.DoEvents();
            var position = field.GetPositionFromCharIndex(field.SelectionStart);
            states.Add(new State(field.Text, field.SelectionStart, field.SelectionLength,
                position.X, position.Y, pointerOffset, iBeam));
            SaveViewport(surface, field, Path.Combine(destination, $"{name}-{states.Count - 1}.png"));
        }
        foreach (var key in keys)
        {
            if (key.Length > 0) SendKeys.SendWait(key);
            Record();
        }

        var line = field.Text.IndexOf("second line", StringComparison.Ordinal);
        Require(line >= 0, "The native pointer fixture lost its target line.");
        var from = field.GetPositionFromCharIndex(line + 1);
        var to = field.GetPositionFromCharIndex(line + 6);
        from.Offset(1, Math.Max(1, field.Font.Height / 2));
        to.Offset(1, Math.Max(1, field.Font.Height / 2));
        Require(field.ClientRectangle.Contains(from) && field.ClientRectangle.Contains(to),
            "The pointer targets fell outside the RichEdit viewport.");
        const int mouseMove = 0x0200, leftDown = 0x0201, leftUp = 0x0202;
        const int setCursor = 0x0020, hitClient = 1, leftButton = 1;
        static nint MouseLocation(Point point) => unchecked((int)((uint)(ushort)point.X | (uint)(ushort)point.Y << 16));
        var previousPointer = Cursor.Position;
        try
        {
            Cursor.Position = field.PointToScreen(from);
            SendMessage(field.Handle, setCursor, field.Handle, hitClient | (mouseMove << 16));
            Record(field.GetCharIndexFromPosition(from), Cursor.Current?.Handle == Cursors.IBeam.Handle);
            SendMessage(field.Handle, leftDown, leftButton, MouseLocation(from));
            try
            {
                Cursor.Position = field.PointToScreen(to);
                SendMessage(field.Handle, mouseMove, leftButton, MouseLocation(to));
            }
            finally { SendMessage(field.Handle, leftUp, 0, MouseLocation(to)); }
            Record();
        }
        finally { Cursor.Position = previousPointer; }
        form.Controls.Remove(surface);
        return states;
    }

</winhost:copy>

Check an edit around an emoji in CRLF source. Then edit and re-seek the tail
of the repeated Blazor README with only a bounded native window.

The workload profile records the phase before each operation so a stopped
process leaves its last position in the trace. Seek at UTF-16 scalar and
line-ending boundaries. Measure through a synchronous native repaint, then
check selection and viewport movement outside the clocks. Restore each
insertion with Backspace before proceeding. Record process peak working set
before final source extraction and screenshot capture. RichTextBox can expose
CRLF as LF, so check the stock result against its verified opening projection.
The Rust backend must recover the original UTF-8 through whole-source Copy.

<winhost:copy id="editor-windows-large-test">
    private static void CheckWindowsLineEndings()
    {
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes("a😀\r\nb\r\n"));
        var field = Input(editor);
        using var form = Mount(editor, field);
        field.Select(1, 2);
        SendKeys.SendWait("x");
        SendKeys.SendWait("{ENTER}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == "ax\r\n" && editor.ReadSourceLine(1) == "\r\n",
            "The native edit did not preserve CRLF after replacing emoji.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(1) == "b\r\n", "Undo did not restore the source line break.");
        field.Undo();
        Require(editor.ReadSourceLine(0) == "a😀\r\n" && field.SelectionStart == 1 && field.SelectionLength == 2,
            "The RichEdit Undo command did not restore the emoji and its selection.");
        Require(field.CanRedo, "The RichEdit command query missed the available source redo.");
        field.Redo();
        Require(editor.ReadSourceLine(0) == "ax\r\n", "The RichEdit Redo command missed the source edit.");
        field.ReadOnly = true;
        SendKeys.SendWait("^z");
        Require(!field.CanUndo && editor.ReadSourceLine(0) == "ax\r\n", "Read-only history changed the source.");
    }

    private static void ReplicaHistory(SoftWrap wrap)
    {
        using var local = HickoryEditor.CreateReplica(10);
        local.ReadOnly = true;
        using var peer = HickoryEditor.CreateReplica(20);
        var a = Input(local);
        var b = Input(peer);
        using var formA = Mount(local, a);
        using var formB = Mount(peer, b);
        Require(local.SetSoftWrap(wrap) && peer.SetSoftWrap(wrap), "Could not set replica wrapping.");
        var outgoing = new List<byte[]>();
        var incoming = new List<byte[]>();
        local.ReplicaUpdateProduced += outgoing.Add;
        peer.ReplicaUpdateProduced += incoming.Add;

        b.SelectedText = "🐝";
        var seed = peer.ReplicaUpdateSince(local.ReplicaStateVector()!)!;
        Require(local.ApplyReplicaUpdate(seed) == ReplicaMergeResult.Applied && !a.CanUndo,
            "The seed entered local history.");
        local.ReadOnly = false;
        Require(!a.CanUndo, "The remote seed appeared on enabling writes.");
        Require(local.RevealSourceOffset(0), "Could not place the local caret.");
        a.SelectedText = "ab";
        Require(outgoing.Count == 1 && peer.ApplyReplicaUpdate(outgoing[0]) == ReplicaMergeResult.Applied,
            "The local edit did not reach the peer.");
        Require(peer.RevealSourceOffset(1), "Could not place the interleaved peer caret.");
        b.SelectedText = "é";
        Require(incoming.Count == 2 && local.ApplyReplicaUpdate(incoming[^1]) == ReplicaMergeResult.Applied &&
            local.ReadSourceLine(0) == "aéb🐝" && a.CanUndo, "The peer edit lost local history.");
        Require(local.ApplyReplicaUpdate(incoming[^1]) == ReplicaMergeResult.Unchanged && outgoing.Count == 1,
            "A duplicate peer update was echoed.");
        a.ReadOnly = true;
        Require(!a.CanUndo, "Read-only RichEdit allowed replica Undo.");
        a.Undo();
        Require(outgoing.Count == 1, "Read-only Undo emitted a packet.");
        a.ReadOnly = false;
        a.Undo();
        Require(outgoing.Count == 2 && local.ReadSourceLine(0) == "é🐝" && a.CanRedo &&
            peer.ApplyReplicaUpdate(outgoing[^1]) == ReplicaMergeResult.Applied && peer.ReadSourceLine(0) == "é🐝",
            "Native Undo did not preserve the interleaved peer edit.");
        a.Redo();
        Require(outgoing.Count == 3 && peer.ApplyReplicaUpdate(outgoing[^1]) == ReplicaMergeResult.Applied &&
            local.ReadSourceLine(0) == "aéb🐝" && peer.ReadSourceLine(0) == "aéb🐝" && !a.CanRedo,
            "Native Redo did not reconverge.");
        Console.WriteLine($"WinForms {wrap} replicas preserved peer text through native Undo and Redo.");
    }

    private static void SavedRoomPreview(Uri address)
    {
        const string saved = "one 😀\r\nsecond café\r\n";
        using var editor = HickoryEditor.CreateReplica(90, Encoding.UTF8.GetBytes(saved));
        using var form = new Form { ClientSize = new Size(560, 240) };
        editor.Dock = DockStyle.Fill;
        form.Controls.Add(editor);
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(15));
        Exception? failure = null;
        var synced = false;
        form.Shown += async (_, _) =>
        {
            try
            {
                var field = Input(editor);
                Require(editor.ReadOnly && editor.ReadSourceLine(0) == "one 😀\r\n" &&
                    editor.RevealSourceOffset(4), "The saved preview was unavailable before connecting.");
                var text = field.Text;
                var selection = editor.SourceSelection;
                await editor.RunReplicaRoomAsync(address, state =>
                {
                    if (state != ReplicaRoomState.Synced) return;
                    Require(!editor.ReadOnly && field.Text == text && editor.SourceSelection == selection && !field.CanUndo,
                        "Admission replaced the saved text window, changed its caret, or introduced history.");
                    synced = true;
                    deadline.Cancel();
                }, deadline.Token);
            }
            catch (Exception error) { failure = error; }
            finally { form.Close(); }
        };
        Application.Run(form);
        if (failure is not null) throw new InvalidOperationException("Preview admission failed.", failure);
        Require(synced, "The saved room preview was never admitted.");
    }

    private static void ContextualCodeWrapping()
    {
        const int padding = 36_000;
        var marker = string.Concat(Enumerable.Repeat("alpha,beta,", 9)) + "🐝tail";
        var prefix = "/*\r\n" + string.Concat(Enumerable.Repeat("quoted, text.\r\n", padding));
        var source = prefix + marker + "\r\n*/\r\n" + marker;
        var caret = prefix.Length + 5;
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var font = new Font(FontFamily.GenericMonospace, 12);
        field.Font = font;
        using var form = Mount(editor, field);
        form.ClientSize = new Size(240, 250);
        Require(editor.RevealSourceOffset(caret) && editor.SetSoftWrap(SoftWrap.Code), "Could not mount wrapped code.");
        var intact = "\n" + marker + "\n*/\n";
        bool HasContext()
        {
            var text = field.Text.Replace("\r\n", "\n", StringComparison.Ordinal);
            var close = text.IndexOf(intact, StringComparison.Ordinal);
            return close >= 0 && !text[(close + intact.Length)..].Contains(marker);
        }
        var deadline = Stopwatch.StartNew();
        while (!HasContext() && deadline.ElapsedMilliseconds < 5000)
        {
            Application.DoEvents();
            Thread.Sleep(10);
        }
        Require(HasContext() && editor.SourceSelection == ((long)caret, 0L) &&
            editor.ReadSourceLine(padding + 1) == marker + "\r\n",
            "Background wrapping moved the caret or lost the multiline context and CRLF.");
        Console.WriteLine("WinForms applied a large background code index without moving the source caret.");
    }

    private static void BalancedWrapping(string readme)
    {
        var prose = string.Concat(Enumerable.Repeat("aa bb cc dddd eeeeee ", 8)).TrimEnd();
        var authored = prose + "\r\nlast 😀";
        using (var editor = new HickoryEditor(Encoding.UTF8.GetBytes(authored)))
        {
            var field = Input(editor);
            using var font = new Font(FontFamily.GenericMonospace, 12);
            field.Font = font;
            using var form = Mount(editor, field);
            form.ClientSize = new Size(244, 216);
            Require(editor.SetSoftWrap(SoftWrap.Prose), "WinForms refused balanced wrapping.");
            Application.DoEvents();
            var seam = field.Text.IndexOf('\n');
            Require(seam is > 1 && seam < prose.Length &&
                field.GetPositionFromCharIndex(seam + 1).Y > field.GetPositionFromCharIndex(0).Y,
                "WinForms did not display a continuation line.");
            var projection = field.Text;
            foreach (var local in new[] { seam, seam + 1 })
            {
                field.Select(local, 0);
                var row = field.GetLineFromCharIndex(local);
                Require(editor.SourceSelection == ((long)seam, 0L), "The wrap sides did not share a source boundary.");
                form.ClientSize = new Size(244, local == seam ? 232 : 216);
                Application.DoEvents();
                Require(field.Text == projection && field.SelectionStart == local &&
                    field.GetLineFromCharIndex(field.SelectionStart) == row,
                    "Reflow moved the RichEdit caret to the other side of the wrap.");
                SendKeys.SendWait("x");
                Application.DoEvents();
                Require(editor.ReadSourceLine(0) == prose.Insert(seam, "x") + "\r\n",
                    "The new key did not edit the shared wrap offset.");
                field.Undo();
                Application.DoEvents();
                Require(editor.ReadSourceLine(0) == prose + "\r\n" && field.SelectionStart == local,
                    "Undo did not restore the RichEdit caret's wrap side.");
            }
            var position = field.GetPositionFromCharIndex(seam + 2);
            var point = unchecked((int)((uint)(ushort)(position.X + 1) | (uint)(ushort)position.Y << 16));
            SendMessage(field.Handle, 0x0201, 1, point);
            SendMessage(field.Handle, 0x0202, 0, point);
            Require(editor.SourceSelection == ((long)(seam + 1), 0L), "A continuation click missed source.");
            SendKeys.SendWait("x");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == prose.Insert(seam + 1, "x") + "\r\n",
                "A continuation edit wrote a projected offset or changed CRLF.");
            field.Undo();
            Application.DoEvents();
            Require(editor.RevealSourceOffset(seam), "Could not restore the first continuation caret.");
            SendKeys.SendWait("{BACKSPACE}");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == prose.Remove(seam - 1, 1) + "\r\n",
                "Backspace deleted only the display break.");
            field.Undo();
            editor.SelectAllSource();
            field.Copy();
            Require(Clipboard.GetText(TextDataFormat.UnicodeText) == authored, "Copy included visual breaks.");
            Require(editor.SetSoftWrap(SoftWrap.Off) && field.Text == authored.Replace("\r\n", "\n", StringComparison.Ordinal)
                && editor.SourceSelection == (0L, (long)authored.Length), "Toggling wrap changed source or selection.");
        }

        const string code = "send(firstArgument, \"keep, 😀 intact\", thirdArgument, fourthArgument, last)";
        var longRow = string.Concat(Enumerable.Repeat(code + "; ", 320)) + "exactTail";
        using (var editor = new HickoryEditor(Encoding.UTF8.GetBytes(longRow + "\r\nFollowing line.")))
        {
            var field = Input(editor);
            using var font = new Font(FontFamily.GenericMonospace, 10);
            field.Font = font;
            using var form = Mount(editor, field);
            form.ClientSize = new Size(450, 216);
            Require(editor.SetSoftWrap(SoftWrap.Code), "WinForms refused wrapping the complete long code row.");
            Application.DoEvents();
            Require(field.Text.Count(c => c == '\n') > 100 && field.TextLength <= 65_536 &&
                field.Text.Split('\n').Count(row => row.Contains("\"keep, 😀 intact\"", StringComparison.Ordinal)) == 320,
                "The native long row lost its code breaks or split an emoji string.");
            var offset = longRow.Length - "exactTail".Length;
            Require(editor.RevealSourceOffset(offset), "WinForms could not reveal the wrapped source tail.");
            SendKeys.SendWait("x");
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == longRow.Insert(offset, "x") + "\r\n",
                "The native long continuation edit missed its authored offset.");
            field.Undo();
            Application.DoEvents();
            Require(editor.ReadSourceLine(0) == longRow + "\r\n", "Native Undo changed the long row.");
        }
        var demo = File.ReadAllText(readme);
        var bytes = Encoding.UTF8.GetBytes(string.Concat(Enumerable.Repeat(demo, 128)) + "\r\n" + code);
        using var large = new HickoryEditor(bytes);
        var largeField = Input(large);
        using var fixedFont = new Font(FontFamily.GenericMonospace, 10);
        largeField.Font = fixedFont;
        using var surface = Mount(large, largeField);
        surface.ClientSize = new Size(278, 216);
        Require(large.SetSoftWrap(SoftWrap.Code), "WinForms refused code wrapping.");
        var last = large.SourceLineCount - 1;
        large.ScrollToSourceLine(last, moveCaret: true);
        Application.DoEvents();
        var displayed = largeField.Text[largeField.Text.LastIndexOf("send(", StringComparison.Ordinal)..];
        Require(largeField.TextLength < 65_536 && displayed.Contains("\n  ", StringComparison.Ordinal) &&
            displayed.Contains("\"keep, 😀 intact\"", StringComparison.Ordinal),
            "The native .NET tail lost continuation indentation or split a quoted string.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(large.ReadSourceLine(last) == "x" + code, "The bounded WinForms tail edit missed source.");
        Console.WriteLine($"The native WinForms wrap replay edited the {bytes.Length}-byte .NET fixture.");
    }

    private static void CompositionReplay()
    {
        const int startComposition = 0x010d, endComposition = 0x010e;
        const string source = "aa bb cc dddd 😀 eeeeee ff gggggg\r\nlast";
        const string emoji = "😀", chosen = "仮";
        var at = source.IndexOf(emoji, StringComparison.Ordinal);
        var line = source[..(source.IndexOf('\n') + 1)];
        foreach (var policy in new[] { SoftWrap.Off, SoftWrap.Prose })
        {
            using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
            var field = Input(editor);
            using var form = Mount(editor, field);
            form.ClientSize = new Size(160, 180);
            Require(editor.SetSoftWrap(policy), "Could not set the RichEdit composition fixture wrap mode.");
            Application.DoEvents();
            Require((field.Text.Count(c => c == '\n') > 1) == (policy == SoftWrap.Prose),
                "The RichEdit fixture did not mount its expected wrap projection.");
            var initial = ((long)at, (long)emoji.Length);
            var local = field.Text.IndexOf(emoji, StringComparison.Ordinal);
            Require(local >= 0, "The source emoji was missing from the RichEdit projection.");
            field.Select(local, emoji.Length);
            Require(editor.SourceSelection == initial, "The RichEdit fixture selected the wrong source range.");

            // Replay the composition boundaries and the intervening native text changes.
            SendMessage(field.Handle, startComposition, 0, 0);
            var prior = emoji;
            foreach (var candidate in new[] { "候補", chosen })
            {
                field.Select(local, prior.Length);
                field.SelectedText = candidate;
                prior = candidate;
                Require(editor.ReadSourceLine(0) == line && editor.SourceSelection == initial && !field.CanUndo,
                    "A private RichEdit candidate changed source, selection, or Undo.");
            }
            SendMessage(field.Handle, endComposition, 0, 0);
            Application.DoEvents();
            var committed = line[..at] + chosen + line[(at + emoji.Length)..];
            Require(editor.ReadSourceLine(0) == committed && editor.ReadSourceLine(1) == "last",
                "RichEdit composition committed a different source range or CRLF.");
            field.Undo();
            Require(editor.ReadSourceLine(0) == line && editor.SourceSelection == initial && !field.CanUndo,
                "One RichEdit Undo did not restore the exact selection and bytes.");
            field.Redo();
            Require(editor.ReadSourceLine(0) == committed, "RichEdit Redo did not restore the committed candidate.");
        }
        Console.WriteLine("Verified RichEdit composition message replay, exact CRLF commit, and single-step Undo in both wrap modes.");
    }

    private static void LargePaste()
    {
        var prefix = string.Concat(Enumerable.Repeat("one café 😀\r\n", 4_000));
        var source = prefix + "TAIL\r\nlast";
        var replacement = string.Concat(Enumerable.Repeat("clipboard 🐝\r\n", 4_000));
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        Require(editor.RevealSourceOffset(prefix.Length), "Could not reveal the distant paste target.");
        field.Select(field.SelectionStart, 4);
        var before = editor.SourceSelection;
        Require(before == ((long)prefix.Length, 4L), "The native selection missed the source tail.");
        field.MaxLength = 32_768;
        Clipboard.SetText(replacement, TextDataFormat.UnicodeText);
        SendMessage(field.Handle, 0x0302, 0, 0);
        string ReadSource() => string.Concat(Enumerable.Range(0, checked((int)editor.SourceLineCount))
            .Select(line => editor.ReadSourceLine(line)));
        Require(ReadSource() == prefix + replacement + "\r\nlast" && field.TextLength <= 32_768,
            "Oversized Paste lost clipboard content or exceeded the native window budget.");
        Require(editor.SourceSelection == ((long)prefix.Length + replacement.Length, 0L),
            "Oversized Paste lost its source caret.");
        field.Undo();
        Require(ReadSource() == source && editor.SourceSelection == before && Input(editor) == field,
            "Undo did not restore the exact source and selection in place.");
        Console.WriteLine("Verified oversized WinForms Paste, bounded native text, exact source, and Undo.");
    }

    private static void WholeDocumentSelection()
    {
        const string row = "one café 😀\r\n";
        var source = string.Concat(Enumerable.Repeat(row, 6_000)) + "last";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        SendKeys.SendWait("^a");
        Require(editor.SourceSelection == (0L, (long)source.Length) &&
                field.SelectionLength == field.TextLength && field.TextLength <= 32_768,
            "Select All did not retain the full source range and bounded native highlight.");
        editor.ScrollToSourceLine(editor.SourceLineCount - 1);
        Application.DoEvents();
        Require(editor.SourceSelection == (0L, (long)source.Length) &&
                field.Text.EndsWith("last", StringComparison.Ordinal) && field.SelectionLength == field.TextLength,
            "A viewport jump lost the whole-document selection.");
        field.Copy();
        Require(Clipboard.GetText(TextDataFormat.UnicodeText) == source,
            "RichEdit Copy returned only the mounted slice or changed Unicode or CRLF.");

        field.ReadOnly = true;
        field.Cut();
        Require(editor.ReadSourceLine(0) == row && editor.SourceSelection.Length == source.Length,
            "Read-only Cut changed the source or selection.");
        field.ReadOnly = false;
        SendKeys.SendWait("{DELETE}");
        Require(editor.ReadSourceLine(0) == "" && editor.SourceSelection == (0L, 0L),
            "Delete did not clear the entire selected source.");
        field.Undo();
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.SourceLineCount == 6_001,
            "Undo did not restore the selection across windows.");
        field.Cut();
        Require(editor.ReadSourceLine(0) == "" && Clipboard.GetText(TextDataFormat.UnicodeText) == source,
            "Cut did not copy and clear the full source.");
        field.Undo();
        Clipboard.SetText("replacement😀\r\n", TextDataFormat.UnicodeText);
        SendKeys.SendWait("^v");
        Require(editor.ReadSourceLine(0) == "replacement😀\r\n" && editor.SourceLineCount == 2,
            "Paste did not replace the whole selection with the clipboard's exact text.");
        field.Undo();
        KeyPressEventHandler refuse = (_, key) => key.Handled = true;
        field.KeyPress += refuse;
        SendKeys.SendWait("x");
        field.KeyPress -= refuse;
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.ReadSourceLine(0) == row,
            "A canceled native key event changed the selection or source.");
        SendKeys.SendWait("x");
        Require(editor.ReadSourceLine(0) == "x" && editor.SourceSelection == (1L, 0L),
            "Typing did not replace the whole source selection.");
        field.Undo();
        Require(editor.ReadSourceLine(0) == row && editor.SourceSelection == (0L, (long)source.Length),
            "Undo did not restore the source and selection after typing.");
        const string emoji = "😀";
        SendMessage(field.Handle, 0x0102, emoji[0], 1);
        Require(editor.SourceSelection == (0L, (long)source.Length) && editor.ReadSourceLine(0) == row,
            "A partial surrogate changed the source or selection.");
        SendMessage(field.Handle, 0x0102, emoji[1], 1);
        Require(editor.ReadSourceLine(0) == emoji && editor.SourceSelection == (2L, 0L),
            "A complete surrogate pair did not replace the full selection.");
        field.Undo();
        SendKeys.SendWait("{RIGHT}");
        Require(editor.SourceSelection == ((long)source.Length, 0L),
            "Right did not collapse the document-wide selection to its authored end.");
        Console.WriteLine("Selected, copied, cut, pasted and deleted across WinForms source windows.");
    }

    [DllImport("user32.dll", EntryPoint = "SendMessageW", ExactSpelling = true)]
    private static extern nint SendMessage(nint window, int message, nint wParam, nint lParam);

    private static void OversizedLine(string output)
    {
        var head = new string('a', 65_536);
        var row = head + "😀 marker " + new string('b', 45_000) + " tail";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(row + "\r\nnext\r\n"));
        var field = Input(editor);
        using var form = Mount(editor, field);
        Require(!editor.RevealSourceOffset(head.Length + 1), "A surrogate interior was accepted.");
        Require(editor.RevealSourceOffset(head.Length) && field.Text.Contains("😀 marker") &&
                field.TextLength <= 32_768, "A deep offset could not be revealed within a bounded window.");
        SendKeys.SendWait("{END}");
        Application.DoEvents();
        Require(field.Text.Contains(" tail") && field.TextLength <= 32_768,
            "End did not reveal the authored line end.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == row + "x\r\n", "The tail edit missed the authored end.");
        SaveViewport(editor, field, Path.Combine(output, "oversized-tail.png"));
        SendKeys.SendWait("^z");
        SendKeys.SendWait("{HOME}");
        Application.DoEvents();
        Require(editor.ReadSourceLine(0) == row + "\r\n" && field.SelectionStart == 0 &&
                field.Text.StartsWith("aaaa", StringComparison.Ordinal) && !field.Text.Contains(" tail"),
            "Undo and Home did not recover the source line and beginning.");
        Console.WriteLine("Reached and edited an oversized WinForms line using bounded native windows.");
    }

    private static void WorkspaceSource()
    {
        var source = string.Concat(Enumerable.Repeat("entry 😀 café\r\n", 15_000)) + "tail";
        using var editor = new HickoryEditor(Encoding.UTF8.GetBytes(source));
        var field = Input(editor);
        using var form = Mount(editor, field);
        var delivered = new List<HickoryEditor.WorkspaceEdit>();
        editor.WorkspaceSourceEdited += delivered.Add;
        var end = source.Length;
        SendKeys.SendWait("^{END}");
        Require(editor.SourceSelection == ((long)end, 0L), "Ctrl+End stopped at the end of the native window.");
        SendKeys.SendWait("^{HOME}");
        Require(editor.SourceSelection == (0L, 0L), "Ctrl+Home stopped at the start of the native window.");
        SendKeys.SendWait("^{END}");
        SendKeys.SendWait("x");
        SendKeys.SendWait("^z");
        SendKeys.SendWait("^y");
        Application.DoEvents();
        Require(delivered.SequenceEqual([
            new HickoryEditor.WorkspaceEdit(0, end, end, "x"),
            new HickoryEditor.WorkspaceEdit(1, end, end + 1, ""),
            new HickoryEditor.WorkspaceEdit(2, end, end, "x"),
        ]) && editor.WorkspaceRevision == 3 && field.TextLength <= 32_768,
            "Local edits and history did not publish an exact, ordered source chain.");
        const string incoming = "😀\r\nnew\r\n";
        Require(!editor.SynchronizeWorkspaceSource(2, incoming, 0) &&
                !editor.SynchronizeWorkspaceSource(3, incoming, 1) &&
                !editor.SynchronizeWorkspaceSource(3, incoming, 3) &&
                editor.ReadSourceLine(editor.SourceLineCount - 1) == "tailx",
            "A rejected workspace update changed the current draft.");
        field.SelectedText = "y";
        Require(editor.SynchronizeWorkspaceSource(4, incoming, 4), "The current source could not be reinstalled.");
        Application.DoEvents();
        SendKeys.SendWait("^z");
        Require(delivered.Count == 3 && editor.WorkspaceRevision == 5 &&
                editor.ReadSourceLine(0) == "😀\r\n" && editor.ReadSourceLine(1) == "new\r\n" &&
                editor.SourceSelection == (4L, 0L),
            "A retired notification or undo crossed into the new workspace source.");
        Console.WriteLine("Verified bounded WinForms workspace edits and revision-checked source replacement.");
    }

    private static void LargeFile(string readme, string output)
    {
        var demo = File.ReadAllBytes(readme);
        var end = Encoding.UTF8.GetBytes("\nWindows workload end");
        var data = new byte[checked(demo.Length * 128 + end.Length)];
        for (var i = 0; i < 128; i++) demo.CopyTo(data, i * demo.Length);
        end.CopyTo(data, demo.Length * 128);

        var elapsed = Stopwatch.StartNew();
        using var editor = new HickoryEditor(data);
        var field = Input(editor);
        using var form = Mount(editor, field);
        var openMs = elapsed.Elapsed.TotalMilliseconds;
        var tail = editor.SourceLineCount - 1;
        editor.ScrollToSourceLine(tail, moveCaret: true);
        Application.DoEvents();
        var units = field.TextLength;
        Require(units <= 32_768 && field.Text.EndsWith("Windows workload end", StringComparison.Ordinal),
            "The WinForms host did not load a bounded final window.");
        SendKeys.SendWait("x");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xWindows workload end", "The native edit missed the source tail.");
        editor.ScrollToSourceLine(0);
        Application.DoEvents();
        Require(!field.Text.Contains("Windows workload end", StringComparison.Ordinal),
            "Scrolling away did not replace the tail window.");
        SendKeys.SendWait("y");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xyWindows workload end", "The native key lost the parked caret.");
        editor.ScrollToSourceLine(0);
        Application.DoEvents();
        SendKeys.SendWait("^z");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xWindows workload end" && field.Text.EndsWith("xWindows workload end", StringComparison.Ordinal),
            "Undo did not restore the previous tail edit after a viewport change.");
        SendKeys.SendWait("^z");
        Require(editor.ReadSourceLine(tail) == "Windows workload end", "Undo lost the first edit across windows.");
        SendKeys.SendWait("^y");
        SendKeys.SendWait("^+z");
        Application.DoEvents();
        Require(editor.ReadSourceLine(tail) == "xyWindows workload end", "Redo did not restore both tail edits.");
        SaveViewport(editor, field, Path.Combine(output, "large-tail.png"));
        Console.WriteLine($"Edited {data.Length} bytes through a {units}-unit native window. Mounted in {openMs:F2} ms.");
    }

    private static void MeasureWorkload(string fixture, string workload, string backend, string output)
    {
        var encoding = new UTF8Encoding(false, true);
        var source = workload switch
        {
            "blazor" => encoding.GetString(File.ReadAllBytes(fixture)),
            "blazor128" => string.Concat(Enumerable.Repeat(encoding.GetString(File.ReadAllBytes(fixture)), 128)),
            "crlf" => string.Concat(Enumerable.Repeat("0123456789abcd\r\n", 1_000_000)),
            "unicode" => string.Concat(Enumerable.Repeat("café 🐝 next ", 1_000_000)),
            _ => throw new ArgumentException("Use workload blazor, blazor128, crlf or unicode."),
        };
        Require(backend is "stock" or "rust", "Use backend stock or rust.");
        Require(source.Length > 24, "Use the full Blazor README for the workload replay.");
        var bytes = encoding.GetBytes(source);
        PrepareCapture(output);
        using var trace = new StreamWriter(Path.Combine(output, "measurements.jsonl")) { AutoFlush = true };
        void Record(object entry) => trace.WriteLine(JsonSerializer.Serialize(entry));
        Record(new
        {
            workload, backend, bytes = bytes.Length, sha256 = Convert.ToHexString(SHA256.HashData(bytes)),
            os = Environment.OSVersion.VersionString, runtime = RuntimeInformation.FrameworkDescription,
            architecture = RuntimeInformation.ProcessArchitecture.ToString(),
        });

        using var font = new Font(FontFamily.GenericMonospace, 10);
        Record(new { phase = "mount" });
        var started = Stopwatch.GetTimestamp();
        using var editor = backend == "rust" ? new HickoryEditor(bytes) : null;
        using var reference = editor is null ? new RichTextBox
        {
            Multiline = true, WordWrap = false, DetectUrls = false, AcceptsTab = true,
            HideSelection = false, ScrollBars = RichTextBoxScrollBars.Both, Text = source,
        } : null;
        var field = editor is null ? reference! : Input(editor);
        Control surface = editor is null ? field : editor;
        field.Font = font;
        field.MaxLength = int.MaxValue;
        using var form = Mount(surface, field);
        surface.Refresh();
        Record(new { phase = "mount", ms = Stopwatch.GetElapsedTime(started).TotalMilliseconds });

        var displayedSource = reference?.Text ?? source;
        Require(displayedSource == source || (reference is not null && displayedSource == source.Replace("\r\n", "\n")),
            "The native control changed the opening source beyond its line ending projection.");
        (long Start, long Length) Selection() =>
            editor?.SourceSelection ?? (field.SelectionStart, field.SelectionLength);
        int SourceBoundary(int offset) => offset > 0 && offset < displayedSource.Length &&
            (char.IsLowSurrogate(displayedSource[offset]) ||
             (displayedSource[offset - 1] == '\r' && displayedSource[offset] == '\n'))
                ? offset - 1 : offset;
        var maxNativeUnits = field.TextLength;
        void Seek(int offset)
        {
            if (editor is not null)
            {
                Require(editor.RevealSourceOffset(offset), $"Could not reveal source offset {offset}.");
            }
            else
            {
                field.Select(offset, 0);
                field.ScrollToCaret();
            }
        }
        void Measure(string phase, int sample, Action action)
        {
            Record(new { phase, sample });
            var start = Stopwatch.GetTimestamp();
            action();
            Application.DoEvents();
            surface.Refresh();
            Record(new { phase, sample, ms = Stopwatch.GetElapsedTime(start).TotalMilliseconds });
            maxNativeUnits = Math.Max(maxNativeUnits, field.TextLength);
        }

        const int samples = 24;
        for (var sample = 1; sample <= samples; sample++)
        {
            var offset = SourceBoundary(displayedSource.Length / samples * sample);
            Measure("seek", sample, () => Seek(offset));
            Require(Selection() == (offset, 0), $"Seek {sample} lost the source caret.");
            Measure("insert", sample, () => SendKeys.SendWait("x"));
            Require(Selection() == (offset + 1, 0), $"Insert {sample} missed the source caret.");
            Record(new { phase = "restore", sample });
            SendKeys.SendWait("{BACKSPACE}");
            Application.DoEvents();
            Require(Selection() == (offset, 0), $"Backspace {sample} missed the inserted text.");
        }

        const int firstVisibleLine = 0x00ce, scrollLines = 0x00b6, horizontalScroll = 0x0114;
        var horizontal = workload == "unicode";
        Seek(horizontal ? 0 : SourceBoundary(displayedSource.Length / 2));
        Application.DoEvents();
        var scrollbar = editor?.Controls.OfType<VScrollBar>().Single();
        var baseLine = scrollbar?.Value ?? 0;
        long Origin() => horizontal ? field.GetPositionFromCharIndex(0).X :
            scrollbar?.Value ?? (long)SendMessage(field.Handle, firstVisibleLine, 0, 0);
        var selection = Selection();
        for (var sample = 1; sample <= samples; sample++)
        {
            var direction = sample % 2 == 1 ? 1 : -1;
            var origin = Origin();
            Measure(horizontal ? "pan-horizontal" : "pan-vertical", sample, () =>
            {
                if (horizontal) SendMessage(field.Handle, horizontalScroll, direction > 0 ? 1 : 0, 0);
                else if (editor is not null) editor.ScrollToSourceLine(baseLine + (direction > 0 ? 8 : 0));
                else SendMessage(field.Handle, scrollLines, 0, direction * 8);
            });
            Require(Origin() != origin && Selection() == selection, $"Pan {sample} failed to move or changed selection.");
        }

        int[] widths = [320, 480, 720, 560];
        for (var sample = 1; sample <= samples; sample++)
        {
            var size = new Size(widths[(sample - 1) % widths.Length], 240);
            Measure("resize", sample, () => form.ClientSize = size);
            Require(surface.Size == size && Selection() == selection, $"Resize {sample} changed the target size or selection.");
        }

        using var process = Process.GetCurrentProcess();
        Record(new { peakWorkingSetBytes = process.PeakWorkingSet64, maxNativeUnits });
        Record(new { phase = "verify source" });
        if (editor is not null)
        {
            Require(maxNativeUnits <= 32_768, "The Rust editor exceeded its native window limit.");
            editor.SelectAllSource();
            SendMessage(field.Handle, 0x0301, 0, 0);
            Require(encoding.GetBytes(Clipboard.GetText(TextDataFormat.UnicodeText)).AsSpan().SequenceEqual(bytes),
                "The Rust editor did not recover the original source bytes.");
        }
        else Require(field.Text == displayedSource, "The stock editor changed the opening text projection.");
        Seek(0);
        Application.DoEvents();
        SaveViewport(surface, field, Path.Combine(output, "viewport.png"));
        Record(new { result = "verified", exactUtf8 = editor is not null || displayedSource == source });
    }

    private static Form Mount(Control surface, RichTextBox field)
    {
        var form = new Form { ClientSize = new Size(560, 240), StartPosition = FormStartPosition.CenterScreen };
        surface.Dock = DockStyle.Fill;
        form.Controls.Add(surface);
        form.Show();
        form.Activate();
        field.Focus();
        Application.DoEvents();
        Require(field.Focused, "The Windows comparison fixture requires an interactive foreground desktop.");
        return form;
    }

    private static RichTextBox Input(HickoryEditor editor) => editor.Controls.OfType<RichTextBox>().Single();

    private static void SaveViewport(Control surface, Control field, string path)
    {
        var hidden = HideCaret(field.Handle);
        try
        {
            surface.Refresh();
            using var bitmap = new Bitmap(surface.Width, surface.Height);
            using (var graphics = Graphics.FromImage(bitmap))
                graphics.CopyFromScreen(surface.PointToScreen(Point.Empty), Point.Empty, surface.Size);
            bitmap.Save(path, ImageFormat.Png);
        }
        finally { if (hidden) ShowCaret(field.Handle); }
    }

    private static void Require(bool condition, string message)
    {
        if (!condition) throw new InvalidOperationException(message);
    }

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool HideCaret(nint window);

    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool ShowCaret(nint window);
}
</winhost:copy>

Mount two RichEdit controls in one foreground window and connect them to the
same disposable room. One socket goes through a loopback relay so the test can
cut both directions while keeping the second editor online. Verify that the
disconnected editor still accepts a draft after admission, that the peer's
caret disappears, and that both controls converge after transport reconnects.
Use the native Undo and Redo commands to verify that reconnect preserves actor
history. Capture both viewports using the same foreground screenshot path as
the stock-control comparison.

<winhost:copy id="editor-winforms-room-reconnect">
    private static void LiveRoomReconnect(Uri address, string capture)
    {
        Require(address.IsLoopback && address.Scheme == "ws",
            "The reconnect witness needs a disposable ws:// loopback room.");
        const string saved = "one 😀\r\nsecond café\r\n";
        const int localActor = 91, peerActor = 92;
        using var local = HickoryEditor.CreateReplica(localActor, Encoding.UTF8.GetBytes(saved));
        using var peer = HickoryEditor.CreateReplica(peerActor);
        using var form = new Form
        {
            Text = "Hickory live room verification", ClientSize = new Size(730, 240),
            StartPosition = FormStartPosition.CenterScreen
        };
        using var panes = new SplitContainer { Dock = DockStyle.Fill };
        form.Controls.Add(panes);
        local.Dock = peer.Dock = DockStyle.Fill;
        panes.Panel1.Controls.Add(local);
        panes.Panel2.Controls.Add(peer);
        using var listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        var relayAddress = new UriBuilder(address)
        {
            Host = IPAddress.Loopback.ToString(), Port = ((IPEndPoint)listener.LocalEndpoint).Port
        }.Uri;
        using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(60));
        using var initialRelay = CancellationTokenSource.CreateLinkedTokenSource(deadline.Token);
        Exception? failure = null;
        var finished = false;
        form.FormClosing += (_, closing) =>
        {
            if (finished) return;
            closing.Cancel = true;
            deadline.Cancel();
        };
        form.Shown += async (_, _) =>
        {
            var left = Input(local);
            var right = Input(peer);
            var localState = ReplicaRoomState.Connecting;
            var peerState = ReplicaRoomState.Connecting;
            var observedOffline = false;
            var relay = ForwardRoom(listener, address, initialRelay.Token);
            var joiningLocal = local.RunReplicaRoomAsync(relayAddress, state =>
            {
                localState = state;
                observedOffline |= state == ReplicaRoomState.Offline;
            }, deadline.Token);
            var joiningPeer = peer.RunReplicaRoomAsync(address, state => peerState = state, deadline.Token);
            static string Source(HickoryEditor editor) => string.Concat(
                Enumerable.Range(0, checked((int)editor.SourceLineCount)).Select(line => editor.ReadSourceLine(line)));
            string lastMilestone = "mount";
            async Task WaitFor(string milestone, Func<bool> reached)
            {
                lastMilestone = milestone;
                while (!reached())
                {
                    if (joiningLocal.IsCompleted) await joiningLocal;
                    if (joiningPeer.IsCompleted) await joiningPeer;
                    if (relay.IsCompleted) await relay;
                    await Task.Delay(25, deadline.Token);
                }
                File.AppendAllLines(Path.Combine(capture, "milestones.txt"), [milestone]);
            }
            Task Converged(string milestone, string expected) => WaitFor(milestone, () =>
                localState == ReplicaRoomState.Synced && peerState == ReplicaRoomState.Synced &&
                Source(local) == expected && Source(peer) == expected);
            try
            {
                form.Activate();
                await Converged("Both controls admitted the saved bytes", saved);
                Require(!local.ReadOnly && !peer.ReadOnly && !left.CanUndo && !right.CanUndo,
                    "Initial room admission was not writable and history-free.");
                Require(right.Focus() && peer.RevealSourceOffset(8), "Could not place the peer caret.");
                await WaitFor("Peer caret visible to the local editor", () => local.PeerCaretOffset(peerActor) == 8);
                Require(local.RevealSourceOffset(0) && peer.RevealSourceOffset(saved.Length - 2),
                    "Could not position both initial edits.");
                left.SelectedText = "local ";
                right.SelectedText = " peer";
                var peerOnly = saved.Insert(saved.Length - 2, " peer");
                var combined = "local " + peerOnly;
                await Converged("Concurrent native edits converged", combined);
                left.Undo();
                await Converged("Native Undo kept the peer edit", peerOnly);
                left.Redo();
                await Converged("Native Redo restored the local edit", combined);

                Require(left.Focus() && local.RevealSourceOffset(0), "Could not publish the local caret.");
                await WaitFor("Local caret visible to the peer", () => peer.PeerCaretOffset(localActor) == 0);
                initialRelay.Cancel();
                await relay;
                await WaitFor("Lost socket and remote caret removal", () =>
                    observedOffline && peer.PeerCaretOffset(localActor) is null);
                Require(!local.ReadOnly && local.RevealSourceOffset(combined.Length),
                    "The admitted editor could not edit after its connection dropped.");
                left.SelectedText = "offline\r\n";
                Require(peer.RevealSourceOffset(0), "Could not place the connected peer edit.");
                right.SelectedText = "online ";
                var online = "online " + combined;
                await WaitFor("Edits accumulated on both sides of the interruption", () =>
                    Source(local) == combined + "offline\r\n" && Source(peer) == online);

                relay = ForwardRoom(listener, address, deadline.Token);
                await Converged("Same mounted controls recovered over WebSocket", online + "offline\r\n");
                Require(right.Focus() && peer.RevealSourceOffset(0), "Could not republish the peer caret.");
                await WaitFor("Peer caret returned after reconnect", () => local.PeerCaretOffset(peerActor) == 0);
                left.Undo();
                await Converged("Undo removed only the offline local edit", online);
                left.Redo();
                await Converged("Redo restored the offline edit on both controls", online + "offline\r\n");
                SaveViewport(local, left, Path.Combine(capture, "local.png"));
                SaveViewport(peer, right, Path.Combine(capture, "peer.png"));
                File.WriteAllText(Path.Combine(capture, "converged.md"), Source(local));
            }
            catch (Exception error) { failure = new InvalidOperationException(lastMilestone, error); }
            finally
            {
                deadline.Cancel();
                try { await Task.WhenAll(joiningLocal, joiningPeer, relay); }
                catch (Exception error) { failure ??= error; }
                finished = true;
                form.Close();
            }
        };
        Application.Run(form);
        if (failure is not null) throw failure;
        Require(File.Exists(Path.Combine(capture, "converged.md")), "The room witness ended before convergence.");
    }

    private static async Task ForwardRoom(TcpListener listener, Uri address, CancellationToken token)
    {
        try
        {
            while (!token.IsCancellationRequested)
            {
                using var client = await listener.AcceptTcpClientAsync(token);
                using var server = new TcpClient();
                await server.ConnectAsync(address.Host, address.Port, token);
                using var copy = CancellationTokenSource.CreateLinkedTokenSource(token);
                using var from = client.GetStream();
                using var to = server.GetStream();
                var send = from.CopyToAsync(to, copy.Token);
                var receive = to.CopyToAsync(from, copy.Token);
                await Task.WhenAny(send, receive);
                copy.Cancel();
                try { await Task.WhenAll(send, receive); }
                catch (IOException) { } // Socket shutdown ends this relay, then the listener can accept a reconnect.
                catch (OperationCanceledException) when (copy.IsCancellationRequested) { }
            }
        }
        catch (OperationCanceledException) when (token.IsCancellationRequested) { }
    }

</winhost:copy>

Run the same C# projection and P/Invoke code without loading WinForms.
This provides a focused bridge check on a host that has a matching Rust
shared library and .NET.

<winhost:copy id="editor-windows-model-project">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <OutputType>Exe</OutputType>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <ItemGroup>
    <Compile Include="../control/NativeBuffer.cs" Link="NativeBuffer.cs"/>
    <Compile Include="../control/TextWindow.cs" Link="TextWindow.cs"/>
    <Compile Include="../control/RoomConnection.cs" Link="RoomConnection.cs"/>
  </ItemGroup>
</Project>
</winhost:copy>

Reject invalid scalar boundaries and obsolete snapshots, preserve line
endings and control bytes, and verify a tail edit in a bounded window over
the large fixture. These checks exercise the native Rust ABI and managed
projection. Native WinForms input and pixel comparison require Windows.
The source-pair witness checks the managed ABI, exact replacement and
backward selection through the same history implementation used by the
control.

<winhost:copy id="editor-windows-model-tests">
using System.Text;
using Hickory.Editor;

static void Require(bool condition, string message)
{
    if (!condition) throw new InvalidOperationException(message);
}

if (args is ["--source-multiple-selections-only"])
{
    VerifySourceMultipleSelections();
    return;
}

if (args is ["--source-pairs-only"])
{
    VerifySourcePairs();
    return;
}

static void VerifySourceMultipleSelections()
{
    const string text = "# 🐝\r\ncall(alpha, alpha)\n";
    using var buffer = new EditorBuffer(Encoding.UTF8.GetBytes(text));
    using var source = buffer.Capture();
    var first = text.IndexOf("alpha", StringComparison.Ordinal);
    var matches = source.FindAllLiterals("alpha", true, CancellationToken.None, SourceSelectionGroup.Limit)!;
    var group = SourceSelectionGroup.FromMatches(source, matches, first + 5)!;
    Require(matches.Length == 2 && group.PrimaryIndex == 1 &&
        source.FindAllLiterals("alpha", true, CancellationToken.None, 1) is null,
        "Find did not retain two exact ranges, choose the next one or enforce the given cap.");
    Require(SourceSelectionGroup.FromMatches(source, [new(3, 4)], 0) is null &&
        SourceSelectionGroup.FromMatches(source, [new(0, 2), new(1, 2)], 0) is null,
        "A range that split a surrogate or overlapped another range was admitted.");

    var paste = group.Prepare(source, "🧪", 0)!.Value;
    Require(paste.Batch.Forward.Length == 2 && buffer.ReplaceMany(source, paste.Batch.Forward, out _),
        "Paste was not a single exact batch.");
    using var pasted = buffer.Capture();
    var after = paste.Group.Normalize(pasted);
    Require(pasted.Read(new(0, pasted.Length)) == "# 🐝\r\ncall(🧪, 🧪)\n" &&
        after.Ranges.Select(range => range.End).SequenceEqual([(long)first + 2, first + 6]),
        "Grouped paste misplaced a UTF-16 boundary.");
    var deletion = after.Prepare(pasted, "", -1)!.Value;
    Require(deletion.Batch.Forward.All(edit => edit.End - edit.Start == 2), "Backspace split a grapheme.");

    var history = new EditHistory();
    history.Record(paste.Batch, group.Primary, after.Primary, groupBefore: group, groupAfter: after);
    Require(history.Replay(buffer, pasted, true, out var selected, out _, out _, out var restored)
        && selected == group.Primary && restored == group, "Undo did not recover the original group.");
    using var undone = buffer.Capture();
    Require(undone.Read(new(0, undone.Length)) == text &&
        history.Replay(buffer, undone, false, out selected, out _, out _, out restored) &&
        selected == after.Primary && restored == after, "Redo did not recover the edited group.");
    using var columns = new EditorBuffer(Encoding.UTF8.GetBytes("pq🙂xy\r\ns\r\nuvwx"));
    using var rows = columns.Capture();
    var last = rows.Line(2)!.Value.Start;
    var rectangle = SourceSelectionGroup.Rectangle(rows, new(4, last + 3));
    Require(rectangle is not null && rectangle.Ranges.SequenceEqual([new(2, 4), new(9, 9), new(last + 3, last + 4)]),
        "Rectangle did not round the scalar and short-row boundaries.");
    var below = new SourceSelectionGroup([new(4, 4)], 0).AddAdjacent(rows, 1)?.AddAdjacent(rows, 1);
    Require(below is not null && below.Ranges.SequenceEqual([new(4, 4), new(9, 9), new(last + 4, last + 4)]),
        "Adding a caret below a short row lost the original column.");
    var above = new SourceSelectionGroup([new(last + 3, last + 3)], 0).AddAdjacent(rows, -1)?.AddAdjacent(rows, -1);
    Require(above?.Primary == new WindowSelection(2, 2) && above.AddAdjacent(rows, -1) is null,
        "Adding a caret above crossed the start or split the Unicode scalar.");
    Console.WriteLine("Verified WinForms source match bounds, grouped history, and scalar-safe column and adjacent carets via the Rust ABI.");
}

static void VerifySourcePairs()
{
    const string text = "# 🧪\r\n```python\r\ncall(price)\r\n```\r\n";
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes(text));
    using var source = editor.Capture();
    var path = Encoding.UTF8.GetBytes("notes.md");
    var from = text.IndexOf("price", StringComparison.Ordinal);
    var before = new WindowSelection(from + 5, from);
    var plan = source.PlanSourcePair(path, before, '[', known: null)
        ?? throw new InvalidOperationException("The C ABI refused a Python selection.");
    Require(plan.Kind == NativeSourcePairPlan.Insert && plan.Closing == ']' &&
        plan.Edit.Start == (nuint)from && plan.Edit.End == (nuint)(from + 5),
        "The managed ABI read a different replacement.");
    var after = new WindowSelection((long)plan.Selection.Start, (long)plan.Selection.End);
    Require(after == new WindowSelection(from + 6, from + 1), "Wrapping lost the backward selection.");
    var batch = ReplacementBatch.Prepare(source, [new(from, from + 5, "[price]")])!;
    var history = new EditHistory();
    Require(editor.ReplaceMany(source, batch.Forward, out _), "The planned batch was refused.");
    history.Record(batch, before, after);
    using var updated = editor.Capture();
    var expected = text.Replace("price", "[price]", StringComparison.Ordinal);
    Require(updated.Read(new SourceSpan(0, updated.Length)) == expected, "Wrapping changed other authored bytes.");
    var tracked = new NativeSourcePair { Open = (nuint)from, Close = (nuint)(from + 6), Opening = '[', Closing = ']' };
    var atCloser = new WindowSelection(from + 6, from + 6);
    Require(updated.PlanSourcePair(path, atCloser, ']', null) is null, "An untracked delimiter skipped.");
    var skipped = updated.PlanSourcePair(path, atCloser, ']', tracked);
    Require(skipped is { Kind: NativeSourcePairPlan.Skip } && skipped.Value.Selection.End == (nuint)(from + 7),
        "The tracked closer did not move the caret.");
    Require(history.Replay(editor, updated, true, out var undone, out _) && undone == before, "Undo lost the original selection.");
    using var restored = editor.Capture();
    Require(restored.Read(new SourceSpan(0, restored.Length)) == text, "Undo changed CRLF or source text.");
    Require(history.Replay(editor, restored, false, out var redone, out _) && redone == after, "Redo lost the wrapped selection.");
    Console.WriteLine("Verified managed delimiter proposals, tracked closer, and exact CRLF history.");
}

if (args is ["--find-only", var findFixture])
{
    VerifyFindAndReplace(findFixture);
    return;
}

static void VerifyFindAndReplace(string findFixture)
{
    const string query = "🐝Marker";
    var text = new string('x', 65_534) + query + "\r\n"
        + string.Concat(Enumerable.Repeat(File.ReadAllText(findFixture), 128)) + "🐝marker\r\naaa\r\n";
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes(text));
    using var snapshot = editor.Capture();
    var start = new SourceSpan(0, 0);
    var head = new SourceSpan(65_534, 65_534 + query.Length);
    var index = text.Length - query.Length - "\r\naaa\r\n".Length;
    var end = new SourceSpan(index, index + query.Length);
    Require(snapshot.FindLiteral(query, start, false, true, default) == head, "Exact Find missed a window seam.");
    Require(snapshot.FindLiteral(query, head, false, false, default) == end, "Folded Find missed the tail.");
    Require(snapshot.FindLiteral(query, end, true, false, default) == head, "Previous missed the opening marker.");
    Require(snapshot.FindLiteral(query, head, true, false, default) == end, "Previous did not wrap.");
    Require(snapshot.FindLiteral("aa", start, true, true, default) == new SourceSpan(text.Length - 4, text.Length - 2),
        "Previous skipped a rightmost overlapping match.");
    try
    {
        snapshot.FindLiteral(query, start, false, true, new CancellationToken(true));
        throw new InvalidOperationException("A cancelled search ran.");
    }
    catch (OperationCanceledException) { }
    Console.WriteLine($"Verified WinForms literal Find on {Encoding.UTF8.GetByteCount(text)} bytes.");

    Require(snapshot.FindAllLiterals(query, true, default) is [var exact] && exact == head,
        "Exact Replace All missed a scan boundary.");
    var ranges = snapshot.FindAllLiterals(query, false, default);
    Require(ranges is [var first, var last] && first == head && last == end,
        "Case-insensitive Replace All missed a match or duplicated a window boundary.");
    const string replacement = "\uFEFFé replacement";
    var batch = ReplacementBatch.Prepare(snapshot, ranges!, replacement, default)!;
    var history = new EditHistory();
    var selection = new SourceSpan(head.Start, end.End);
    var after = batch.MapSelection(selection);
    Require(after == new SourceSpan(head.Start, end.End + 2 * (replacement.Length - query.Length)),
        "The batch rebased the selection incorrectly.");
    Require(editor.ReplaceMany(snapshot, batch.Forward, out var packet) && packet is null, "Rust rejected the standalone batch.");
    history.Record(batch, selection, after);
    Require(!editor.ReplaceMany(snapshot, batch.Forward, out _), "A stale batch was accepted.");
    using var changed = editor.Capture();
    var expected = text.Replace(query, replacement, StringComparison.OrdinalIgnoreCase);
    Require(changed.Read(new SourceSpan(0, changed.Length)) == expected, "The batch changed unrelated source.");
    Require(history.Replay(editor, changed, true, out var restoredSelection, out var undo) &&
        restoredSelection == selection && undo.Batch?.Length == 2 && !history.Available(true),
        "One Undo did not restore both matches and the original selection.");
    using var restored = editor.Capture();
    Require(restored.Read(new SourceSpan(0, restored.Length)) == text, "Undo changed exact source.");
    Require(history.Replay(editor, restored, false, out var redoSelection, out var redo) &&
        redoSelection == after && redo.Batch?.Length == 2, "Redo did not restore the batch and selection.");
    using var redone = editor.Capture();
    Require(redone.Read(new SourceSpan(0, redone.Length)) == expected, "Redo changed exact source.");

    using var dense = new EditorBuffer(Encoding.UTF8.GetBytes(new string('a', 10_001)));
    using var denseSource = dense.Capture();
    Require(denseSource.FindAllLiterals("a", true, default) is null, "Search exported a partial dense batch.");
    using var overlapping = new EditorBuffer(Encoding.UTF8.GetBytes("aaaaa\r\n"));
    using var overlappingSource = overlapping.Capture();
    var adjacent = overlappingSource.FindAllLiterals("aa", true, default);
    Require(adjacent is [var firstAdjacent, var secondAdjacent] &&
        firstAdjacent == new SourceSpan(0, 2) && secondAdjacent == new SourceSpan(2, 4),
        "Replace All used overlapping matches.");
    var deletion = ReplacementBatch.Prepare(overlappingSource, adjacent!, "", default)!;
    Require(ReplacementBatch.Prepare(overlappingSource, [new SourceSpan(5, 6)], "", default) is null,
        "A replacement split CRLF.");
    var adjacentHistory = new EditHistory();
    Require(overlapping.ReplaceMany(overlappingSource, deletion.Forward, out _), "Rust rejected adjacent deletions.");
    adjacentHistory.Record(deletion, start, start);
    using var erased = overlapping.Capture();
    Require(adjacentHistory.Replay(overlapping, erased, true, out _), "Undo rejected coincident inverse insertions.");
    using var complete = overlapping.Capture();
    Require(complete.Read(new SourceSpan(0, complete.Length)) == "aaaaa\r\n", "Undo misplaced adjacent deletions.");
    Console.WriteLine("Verified WinForms Replace All, exact Undo/Redo, selection, stale and dense guards.");

    using var seeder = new EditorBuffer(73);
    using var local = new EditorBuffer(74);
    using var peer = new EditorBuffer(75);
    using var empty = seeder.Capture();
    Require(seeder.Replace(empty, start, "mark mid mark", out var seed) && seed is not null &&
        local.Merge(seed) == 1 && peer.Merge(seed) == 1, "Could not seed the two WinForms replicas.");
    using var planSource = local.Capture();
    var roomRanges = planSource.FindAllLiterals("mark", true, default)!;
    var roomBatch = ReplacementBatch.Prepare(planSource, roomRanges, "\uFEFFé", default)!;
    Require(local.ReplaceMany(planSource, roomBatch.Forward, out var roomEdit) && roomEdit is not null &&
        peer.Merge(roomEdit) == 1, "The peer rejected the Replace All batch.");
    using var otherSource = peer.Capture();
    Require(peer.Replace(otherSource, new SourceSpan(4, 4), "!", out var independent) && independent is not null &&
        local.Merge(independent) == 1, "Could not insert the concurrent peer edit.");
    var mirror = "\uFEFFé m!id \uFEFFé";
    foreach (var (undoRoom, wanted) in new[] { (true, "mark m!id mark"), (false, mirror) })
    {
        var observations = new List<ReplicaSourceEdit>();
        var update = local.Replay(undoRoom, observations);
        Require(update is { Length: > 0 } && peer.Merge(update) == 1, "Peer rejected collaborative history.");
        foreach (var edit in observations)
            mirror = mirror[..(int)edit.Start] + edit.Text + mirror[(int)edit.End..];
        using var localSource = local.Capture();
        using var peerSource = peer.Capture();
        Require(mirror == wanted && localSource.Read(new SourceSpan(0, localSource.Length)) == wanted &&
            peerSource.Read(new SourceSpan(0, peerSource.Length)) == wanted, "Room history lost the peer edit or diverged.");
        if (undoRoom) Require(!local.CanReplay(true), "Undo split the batch into multiple transactions.");
    }
    Console.WriteLine("Two WinForms model replicas preserved a peer insertion across one-step Replace All, Undo and Redo.");
}

if (args is ["--large-paste-only"])
{
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes("start\r\nTAIL\r\n"));
    using var snapshot = editor.Capture();
    var window = TextWindow.Load(snapshot, 0, 2);
    var expected = string.Concat(Enumerable.Repeat("pasted 🐝\r\n", 4_000));
    var incoming = expected.Replace("\r\n", "\n", StringComparison.Ordinal);
    Require(window.OversizedNativePaste(incoming, 4) == expected && window.OversizedNativePaste(expected, 4) == expected,
        "Oversized clipboard conversion changed Unicode or CRLF.");
    var available = TextWindow.Limit - window.Text.Length + 4;
    var fits = string.Concat(Enumerable.Repeat("\r\n", available));
    Require(window.OversizedNativePaste(fits, 4) is null, "A native paste at the window limit was intercepted.");
    Require(window.OversizedNativePaste(fits + "x", 4) is not null, "The native window limit was exceeded.");
    Console.WriteLine("Verified WinForms oversized clipboard admission and line endings.");
    return;
}

if (args is ["--room-only", var endpoint])
{
    const string baseline = "one 😀\r\nsecond café\r\n";
    using var local = new RoomPeer(41, Encoding.UTF8.GetBytes(baseline));
    using var peer = new RoomPeer(42);
    using var deadline = new CancellationTokenSource(TimeSpan.FromSeconds(25));
    using var firstConnection = CancellationTokenSource.CreateLinkedTokenSource(deadline.Token);
    var address = new Uri(endpoint);
    Require(local.Text == baseline && local.HasPreview, "The saved source was unavailable before opening a socket.");
    var requested = new TaskCompletionSource(TaskCreationOptions.RunContinuationsAsynchronously);
    var approval = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
    var localTask = local.Connect(address, firstConnection.Token, token =>
    {
        requested.TrySetResult();
        return approval.Task.WaitAsync(token);
    });
    var peerTask = peer.Connect(address, deadline.Token);
    async Task WaitFor(string expected, bool includeLocal = true)
    {
        while (peer.State != ReplicaRoomState.Synced || peer.Text != expected ||
            (includeLocal && (local.State != ReplicaRoomState.Synced || local.Text != expected)))
        {
            if (peerTask.IsFaulted) await peerTask;
            if (includeLocal && localTask.IsFaulted) await localTask;
            await Task.Delay(25, deadline.Token);
        }
    }
    async Task WaitForCaret(RoomPeer observer, uint actor, long? offset)
    {
        while (observer.PeerCaret(actor) != offset) await Task.Delay(25, deadline.Token);
    }

    try
    {
        await requested.Task.WaitAsync(deadline.Token);
        await WaitFor(baseline, includeLocal: false);
        Require(local.HasPreview && local.Text == baseline && local.State != ReplicaRoomState.Synced,
            "The saved preview was promoted before workspace approval.");
        approval.SetResult(true);
        await WaitFor(baseline);
        Require(!local.HasPreview && !local.CanUndo && !peer.CanUndo, "Admission did not hand off a history-free source.");
        using (var denied = new RoomPeer(44, Encoding.UTF8.GetBytes(baseline)))
        {
            await denied.Connect(address, deadline.Token, _ => Task.FromResult(false));
            Require(denied.State == ReplicaRoomState.PreviewConflict && denied.HasPreview && denied.Text == baseline,
                "A refusal discarded the saved preview or admitted a replica.");
        }
        var staleSource = baseline.Replace("\r\n", "\n", StringComparison.Ordinal);
        using (var stale = new RoomPeer(43, Encoding.UTF8.GetBytes(staleSource)))
        {
            await stale.Connect(address, deadline.Token);
            Require(stale.State == ReplicaRoomState.PreviewConflict && stale.HasPreview && stale.Text == staleSource,
                "A different server revision replaced a readable preview.");
        }
        local.PlaceCaret(0);
        peer.PlaceCaret(8);
        await WaitForCaret(local, 42, 8);
        await WaitForCaret(peer, 41, 0);
        local.Insert(0, "ab");
        await WaitFor("ab" + baseline);
        peer.Insert(1, "é");
        await WaitFor("aéb" + baseline);
        await WaitForCaret(local, 42, 11);
        local.Replay(undo: true);
        await WaitFor("é" + baseline);
        await WaitForCaret(local, 42, 9);
        local.Replay(undo: false);
        await WaitFor("aéb" + baseline);
        var merged = local.Text;

        firstConnection.Cancel();
        await localTask;
        await WaitForCaret(peer, 41, null);
        local.Insert(merged.Length, "Offline\r\n");
        peer.Insert(0, "Peer ");
        await WaitFor("Peer " + merged, includeLocal: false);

        localTask = local.Connect(address, deadline.Token);
        await WaitFor("Peer " + merged + "Offline\r\n");
        await WaitForCaret(local, 42, 16);
        local.PlaceCaret(0);
        await WaitForCaret(peer, 41, 0);
        Require(local.CanUndo && peer.CanUndo, "Reconnect discarded causal history.");
    }
    finally
    {
        deadline.Cancel();
        await Task.WhenAll(localTask, peerTask);
    }
    Console.WriteLine("Two WinForms room transports checked delayed admission, ordered source edits, peer carets, and offline catch-up.");
    return;
}

if (args.SequenceEqual(["--replicas-only"]))
{
    using var local = new EditorBuffer(10u);
    using var peer = new EditorBuffer(20u);
    using var empty = peer.Capture();
    Require(peer.Replace(empty, new SourceSpan(0, 0), "🐝\r\nsecond\r\n", out var seed) && seed is { Length: > 0 },
        "A replica could not seed Unicode and CRLF.");
    Require(local.Merge(peer.UpdateSince(local.StateVector()!)!) == 1 && !local.CanReplay(undo: true),
        "A remote seed entered local history.");
    using var replicaBase = local.Capture();
    var top = local.Anchor(replicaBase, replicaBase.Line(1)!.Value.Start, right: true);
    Require(top is not null && local.Replace(replicaBase, new SourceSpan(0, 0), "ab", out var insertion) &&
        insertion is { Length: > 0 } && peer.Merge(insertion) == 1, "The local insertion did not reach the peer.");
    Require(!local.Replace(replicaBase, new SourceSpan(0, 0), "stale"), "A stale replica revision was writable.");
    using var peerBase = peer.Capture();
    Require(peer.Replace(peerBase, new SourceSpan(1, 1), "é", out var interleaved) &&
        interleaved is { Length: > 0 } && local.Merge(interleaved) == 1 &&
        local.Merge(interleaved) == 0, "The peer insertion did not integrate exactly once.");

    void Confirm(string source)
    {
        foreach (var replica in new[] { local, peer })
        {
            using var current = replica.Capture();
            Require(current.Read(new SourceSpan(0, current.Length)) == source, "The replicas lost exact source bytes.");
        }
        using var localRevision = local.Capture();
        Require(local.Resolve(top) == localRevision.Line(1)!.Value.Start, "The viewport anchor left its source row.");
    }
    Confirm("aéb🐝\r\nsecond\r\n");
    Require(local.Merge([255]) == -1 && local.CanReplay(undo: true), "A refused update discarded local history.");
    Require(local.Replay(undo: true) is { Length: > 0 } undo && peer.Merge(undo) == 1 &&
        local.CanReplay(undo: false) && !local.CanReplay(undo: true), "Undo did not replay a local transaction.");
    Confirm("é🐝\r\nsecond\r\n");
    Require(local.Replay(undo: false) is { Length: > 0 } redo && peer.Merge(redo) == 1 &&
        !local.CanReplay(undo: false), "Redo did not publish a new transaction.");
    Confirm("aéb🐝\r\nsecond\r\n");
    Require(replicaBase.Read(new SourceSpan(0, replicaBase.Length)) == "🐝\r\nsecond\r\n",
        "Collaboration mutated a retained source revision.");
    const string saved = "aéb🐝\r\nsecond\r\n";
    using var preview = new EditorBuffer(30u, Encoding.UTF8.GetBytes(saved));
    using var displayed = preview.Capture();
    Require(displayed.Read(new SourceSpan(0, displayed.Length)) == saved &&
        !preview.Replace(displayed, new SourceSpan(0, 0), "blocked") && !preview.AdmitSavedPreview(),
        "A preview was not immediately readable and protected.");
    Require(preview.Merge(local.UpdateSince(preview.StateVector()!)!) == 1 && preview.HasSavedPreview &&
        preview.AdmitSavedPreview() && !preview.HasSavedPreview && !preview.CanReplay(undo: true),
        "An exact preview could not hand off to a history-free replica.");
    Require(!preview.Replace(displayed, new SourceSpan(0, 0), "stale") &&
        displayed.Read(new SourceSpan(0, displayed.Length)) == saved, "The retired preview became writable or unreadable.");
    using var admitted = preview.Capture();
    Require(preview.Replace(admitted, new SourceSpan(0, 0), "live", out var afterAdmission) &&
        afterAdmission is { Length: > 0 }, "The live source remained protected after admission.");
    IReadOnlyDictionary<uint, byte[]> positions = new Dictionary<uint, byte[]>();
    var observer = new RoomPresence(40, () => null, current => positions = current);
    var sender = new RoomPresence(41, () => [1, 2, 3], _ => { });
    byte[] AwarenessPayload(byte[] frame)
    {
        var reader = new RoomWire(frame, 1);
        Require(reader.Number() == 1, "A presence packet used the wrong envelope.");
        return reader.Payload().ToArray();
    }
    var arrival = AwarenessPayload(sender.Poll()!);
    observer.Receive(arrival);
    Require(positions.TryGetValue(41, out var caret) && caret.SequenceEqual(new byte[] { 1, 2, 3 }),
        "A caret packet lost its relative position.");
    observer.Receive([255]);
    Require(positions.ContainsKey(41), "Malformed awareness discarded a peer.");
    observer.Receive(AwarenessPayload(sender.Depart()));
    observer.Receive(arrival);
    Require(positions.Count == 0, "A late caret packet revived a departed peer.");
    Console.WriteLine("WinForms replica ABI passed state-vector catch-up, anchors, stale refusal, Unicode, CRLF, Undo and Redo.");
    return;
}

static void VerifyWrapping(string? readme)
{
    static uint[] Advances(string text) => Enumerable.Range(0, text.Length + 1).Select(value => (uint)value).ToArray();
    static void VerifySeam(TextWindow window)
    {
        var first = window.Text.IndexOf('\n');
        var seam = window.WrapBoundary(first) ?? throw new InvalidOperationException("Missing the wrap seam.");
        var upstream = window.Selection(new LocalSpan(seam.Start, seam.Start));
        var downstream = window.Selection(new LocalSpan(seam.End, seam.End));
        Require(upstream.Range == downstream.Range && upstream.BeforeWrap && !downstream.BeforeWrap &&
            window.Project(upstream) == new LocalSpan(seam.Start, seam.Start) &&
            window.Project(downstream) == new LocalSpan(seam.End, seam.End),
            "The two visual caret positions did not round trip through their shared source offset.");
    }
    var perScalar = MeasuredWrap.ScalarAdvances("a😀b", [2, 6, 8], 8);
    var perUnit = MeasuredWrap.ScalarAdvances("a😀b", [2, 6, 6, 8], 8);
    Require(perScalar is not null && perUnit is not null && perScalar.SequenceEqual(perUnit) &&
        perScalar.SequenceEqual([0u, 2u, 0u, 6u, 8u]), "GDI extents disagreed on Unicode scalar boundaries.");
    Require(MeasuredWrap.ScalarAdvances("a😀b", [2, 1, 8], 8) is null &&
        MeasuredWrap.ScalarAdvances("a😀b", [2, 6, 8], 9) is null &&
        MeasuredWrap.ScalarAdvances("a😀b", [2, 6], 6) is null, "An invalid GDI extent array was accepted.");
    const string prose = "aa bb cc dddd eeeeee";
    const string second = "last 😀";
    const string authored = prose + "\r\n" + second;
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes(authored));
    using var baseRevision = editor.Capture();
    var window = TextWindow.Load(baseRevision, 0, 1)
        .Wrap(line => MeasuredWrap.Breaks(line, Advances(line), 10, 0, SoftWrap.Prose), 0);
    Require(window.Text == "aa bb \ncc dddd \neeeeee\nlast 😀", "Rust returned the wrong balanced rows.");
    Require(window.Source(6) == 6 && window.Source(7) == 6 &&
        window.Local(6) == 7 && window.Local(6, beforeWrap: true) == 6,
        "The pointing sides of a soft break lost their shared source boundary.");
    VerifySeam(window);
    Require(!window.IntersectsWrap(new LocalSpan(7, 7)) && window.IntersectsWrap(new LocalSpan(6, 7)),
        "The source transaction guard lost its display break boundary.");
    Require(window.Local(prose.Length + 1) is null && window.Source(window.Text.Length) == authored.Length,
        "The wrap projection changed CRLF or the compound glyph at EOF.");
    var partial = window.Project(new SourceSpan(2, 6));
    Require(partial == new LocalSpan(2, 6), "An aligned selection consumed the next visual line.");
    var caret = window.Local(7)!.Value;
    var native = window.Text.Insert(caret, "x");
    var edit = TextEdit.Find(window.Text, native, new LocalSpan(caret, caret));
    var span = new SourceSpan(window.Source(edit.Before.Start), window.Source(edit.Before.End));
    Require(span == new SourceSpan(7, 7) && editor.Replace(baseRevision, span, edit.Text),
        "A continuation insertion missed its authored source.");
    using var changed = editor.Capture();
    Require(changed.Read(new SourceSpan(0, changed.Length)) == authored.Insert(7, "x"),
        "A cosmetic break leaked into the source.");
    var undo = new EditHistory();
    undo.Record(span.Start, "", "x", span, new SourceSpan(8, 8));
    Require(undo.Replay(editor, changed, true, out var before) && before == span, "Undo lost the source anchor.");
    using var restored = editor.Capture();
    Require(restored.Read(new SourceSpan(0, restored.Length)) == authored, "Undo changed CRLF bytes.");
    var leading = window.Selection(new LocalSpan(6, 6));
    Require(editor.Replace(restored, leading.Range, "!"), "Could not edit the leading side of a wrap.");
    using var seamEdit = editor.Capture();
    undo.Record(leading.Start, "", "!", leading, new SourceSpan(leading.End + 1, leading.End + 1));
    Require(undo.Replay(editor, seamEdit, true, out var seamRestore) &&
        seamRestore == leading && window.Project(seamRestore) == new LocalSpan(6, 6),
        "Undo lost the before-wrap side of the caret.");
    using var afterSeamRestore = editor.Capture();
    Require(afterSeamRestore.Read(new SourceSpan(0, afterSeamRestore.Length)) == authored,
        "Undo at a wrap did not restore the exact authored source.");

    const string code = "send(first, \"keep, 😀 intact\", last)";
    using var document = new EditorBuffer(Encoding.UTF8.GetBytes(code));
    using var codeRevision = document.Capture();
    var wrappedCode = TextWindow.Load(codeRevision, 0, 0)
        .Wrap(line => MeasuredWrap.Breaks(line, Advances(line), 23, 2, SoftWrap.Code), 2);
    Require(wrappedCode.Text.Contains("\n  ", StringComparison.Ordinal) &&
        wrappedCode.Text.Split('\n').Any(line => line.Contains("\"keep, 😀 intact\"", StringComparison.Ordinal)),
        "Code wrapping split a quoted string or lost its continuation indent.");
    VerifySeam(wrappedCode);
    var pair = code.IndexOf("😀", StringComparison.Ordinal);
    Require(wrappedCode.Local(pair + 1) is null &&
        wrappedCode.Source(wrappedCode.Local(pair + 2)!.Value) == pair + 2,
        "The Rust UTF-8 boundary disagreed with the native UTF-16 boundary.");

    foreach (var mode in new[] { SoftWrap.Prose, SoftWrap.Code })
    {
        var unit = mode == SoftWrap.Code ? code + "; " : prose + " ";
        var repeated = string.Concat(Enumerable.Repeat(unit, 650)) + "exactTail";
        using var complete = new EditorBuffer(Encoding.UTF8.GetBytes(repeated + "\r\nFinal line."));
        using var revision = complete.Capture();
        var indent = mode == SoftWrap.Code ? 2 : 0;
        var mounted = TextWindow.Load(revision, 0, 1)
            .Wrap(row => MeasuredWrap.Breaks(row, Advances(row), 42, (uint)indent, mode), indent);
        var at = repeated.Length - "exactTail".Length;
        var displayed = mounted.Local(at) ?? throw new InvalidOperationException("Missing the wrapped tail.");
        Require(mounted.HasWraps && mounted.Text.Count(c => c == '\n') > 100 &&
            mounted.End == revision.Length && mounted.Text[displayed..].StartsWith("exactTail", StringComparison.Ordinal),
            "The complete long row lost its wraps or exact source tail.");
        var editAt = mounted.Source(displayed);
        var change = new SourceSpan(editAt, editAt);
        Require(editAt == at && complete.Replace(revision, change, "x"), "The long continuation edit missed source.");
        using var edited = complete.Capture();
        Require(edited.Read(edited.Line(0)!.Value) == repeated.Insert(at, "x") + "\r\n",
            "The long continuation edit changed authored bytes.");
    }

    var oversized = string.Concat(Enumerable.Repeat(code + "; ", 1200));
    using var clipped = new EditorBuffer(Encoding.UTF8.GetBytes("Header\r\n" + oversized));
    using var clippedRevision = clipped.Capture();
    var prefix = TextWindow.Load(clippedRevision, 0, 1);
    var suffix = TextWindow.AtOffset(clippedRevision, 1, clippedRevision.Length);
    int[] UnexpectedBreaks(string row) => row.Contains("send(", StringComparison.Ordinal)
        ? throw new InvalidOperationException("A clipped row reached the wrap solver.") : [];
    Require(!prefix.Wrap(UnexpectedBreaks, 2).HasWraps && !suffix.Wrap(UnexpectedBreaks, 2).HasWraps,
        "A clipped window installed a wrap projection.");

    var denseRow = new string('x', 30_000);
    using var dense = new EditorBuffer(Encoding.UTF8.GetBytes(denseRow));
    using var denseRevision = dense.Capture();
    var denseWindow = TextWindow.Load(denseRevision, 0, 0)
        .Wrap(row => Enumerable.Range(1, row.Length - 1).ToArray(), 2);
    Require(denseWindow.Text == denseRow && !denseWindow.HasWraps,
        "A row with too many display seams exceeded the projection allowance.");
    if (readme is not null)
    {
        var demo = File.ReadAllText(readme);
        var bytes = Encoding.UTF8.GetBytes(string.Concat(Enumerable.Repeat(demo, 128)) + "\r\n" + code);
        using var large = new EditorBuffer(bytes);
        using var largeRevision = large.Capture();
        var line = largeRevision.Lines - 1;
        var ending = TextWindow.Load(largeRevision, line - 20, line)
            .Wrap(row => MeasuredWrap.Breaks(row, Advances(row), 23, 2, SoftWrap.Code), 2);
        var sourceTail = largeRevision.Line(line)!.Value;
        var start = ending.Local(sourceTail.Start)!.Value;
        Require(ending.End == largeRevision.Length && ending.Text.Length < 65_536 &&
            ending.Text[start..].Contains("\n  ", StringComparison.Ordinal),
            "The bounded WinForms projection did not wrap the .NET tail.");
        var tailEdit = new SourceSpan(ending.Source(start), ending.Source(start));
        Require(tailEdit.Start == sourceTail.Start && large.Replace(largeRevision, tailEdit, "x"),
            "The bounded wrap projection missed the .NET source tail.");
        using var updated = large.Capture();
        Require(updated.Read(updated.Line(line)!.Value) == "x" + code, "A tail edit changed unrelated source.");
        Console.WriteLine($"The WinForms model edited the {bytes.Length}-byte .NET fixture with {ending.Text.Length} projected UTF-16 units.");
    }
    Console.WriteLine("WinForms wrap model passed long prose and code rows, clipped edges, projection limits, Unicode extents, and exact source edits.");
}

static async Task VerifyCodeContext()
{
    const int padding = 36_000;
    var marker = string.Concat(Enumerable.Repeat("alpha,beta,", 9)) + "🐝tail";
    var prefix = "/*\r\n" + string.Concat(Enumerable.Repeat("quoted, text.\r\n", padding));
    var source = prefix + marker + "\r\n*/\r\n" + marker;
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes(source));
    using var original = editor.Capture();
    var row = padding + 1;
    TextWindow Project(EditorBuffer.Snapshot snapshot, CodeWrapHandle? index) =>
        TextWindow.Load(snapshot, row - 1, row + 2).Wrap((text, span) =>
            MeasuredWrap.Breaks(text, offset => (uint)offset, 22, 2, SoftWrap.Code, index, span), 2);
    var intact = "\n" + marker + "\n*/\n";
    Require(!Project(original, null).Text.Contains(intact), "The isolated row unexpectedly inherited a preceding comment.");
    using var index = await Task.Run(original.IndexCode);
    Require(index is not null, "Could not index the large native source revision.");
    var projected = Project(original, index);
    var close = projected.Text.IndexOf(intact, StringComparison.Ordinal);
    Require(close >= 0 && !projected.Text[(close + intact.Length)..].Contains(marker),
        "The indexed window mixed identical text inside and outside a comment.");
    var caret = (long)prefix.Length + 5;
    Require(projected.Local(caret) is int local && projected.Source(local) == caret,
        "Contextual wraps changed the authored caret.");
    Require(editor.Replace(original, new SourceSpan(0, 2), "ok"), "Could not edit the distant delimiter.");
    using var changed = editor.Capture();
    using var replacement = await Task.Run(changed.IndexCode);
    Require(replacement is not null && !Project(changed, replacement).Text.Contains(intact) &&
        changed.Read(new SourceSpan(0, changed.Length)) == "ok" + source[2..],
        "The new wrap revision lost the delimiter edit or original CRLF.");
    Console.WriteLine("WinForms model preserved multiline context, CRLF and source offsets across a large scan and a distant edit.");
}

if (args is ["--code-context-only"])
{
    await VerifyCodeContext();
    return;
}

if (args.FirstOrDefault() == "--wrap-only")
{
    VerifyWrapping(args.Length == 2 ? args[1] : null);
    return;
}

if (args is ["--opening-markdown-only", var markdownFixture])
{
    const string table = "| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\n";
    const string head = "Start 😀 $x^2$\r\n\r\n" + table;
    var markdownSource = head + string.Concat(Enumerable.Repeat(File.ReadAllText(markdownFixture), 128)) + "\r\n\r\n" + table;
    var utf8 = Encoding.UTF8.GetBytes(markdownSource);
    using var document = new EditorBuffer(utf8);
    using var baseRevision = document.Capture();
    var timer = System.Diagnostics.Stopwatch.StartNew();
    var opening = baseRevision.ReadMarkdownOpening(includeEquations: false, includeInline: true);
    var openingTime = timer.Elapsed.TotalMilliseconds;
    timer.Restart();
    var exact = baseRevision.ReadMarkdownBlocks(includeInline: true);
    var fullTime = timer.Elapsed.TotalMilliseconds;
    Require(opening is [{ Equation: "x^2" }, { First: 2, Rows.Length: 2 }] && exact.Length > opening.Length,
        "The bounded .NET preview lost opening content or included distant blocks.");
    var formula = opening[0].InlineSpan;
    Require(formula == exact[0].InlineSpan && formula is { } range && baseRevision.Read(range) == "$x^2$",
        "The provisional formula lost its exact UTF-16 span.");
    var provisional = opening[1].Rows![1][1];
    var writable = exact[1].Rows![1][1];
    Require(provisional is { Text: "3", Span: null } && writable is { Text: "3", Span: not null } &&
        !document.ReplaceMarkdownCell(baseRevision, provisional, "refused"), "A provisional cell granted write access.");
    Require(document.Replace(baseRevision, new SourceSpan(0, 0), "a") &&
        !document.ReplaceMarkdownCell(baseRevision, writable, "stale"), "A stale exact index granted write access.");
    using var updatedRevision = document.Capture();
    var updated = updatedRevision.ReadMarkdownBlocks(includeInline: true)[1].Rows![1][1];
    Require(document.ReplaceMarkdownCell(updatedRevision, updated, "27"), "The updated exact range refused a plain cell edit.");
    using var result = document.Capture();
    Require(result.Line(4) is { } line && result.Read(line) == "| Oslo | 27 |\r\n",
        "The verified cell edit reached the wrong bytes.");
    Console.WriteLine($"{utf8.Length:N0} bytes: opening index {openingTime:F1} ms, full index {fullTime:F1} ms.");
    return;
}

if (args.SequenceEqual(["--markdown-viewport-only"]))
{
    VerifyMarkdownViewport();
    return;
}

static void VerifyMarkdownViewport()
{
    const string table = "| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n";
    var dense = "😀 " + string.Concat(Enumerable.Repeat("$x^2$ ", 60_000)) + "\r\n\r\n" + table;
    using var editor = new EditorBuffer(Encoding.UTF8.GetBytes(dense));
    using var source = editor.Capture();
    var reading = source.ReadMarkdownBlocks(includeInline: true);
    Require(reading.Length == 60_001 && reading[0].InlineSpan == new SourceSpan(3, 8),
        "The exact scan lost a dense formula or its UTF-16 coordinate.");
    var index = new MarkdownPreviewIndex(reading);
    var last = 3 + 59_999 * 6;
    var window = TextWindow.AtOffset(source, 0, last);
    var visible = new SourceSpan(window.Source(0), window.Source(window.Text.Length));
    var expected = reading.Where(block => block.InlineSpan is { } span && span.Start >= visible.Start && span.End <= visible.End);
    Require(index.InlineIn(visible).SequenceEqual(expected) && index.BlocksIn(2, 3).Single().Rows is { Length: 2 },
        "Lookup disagreed with the clipped source slice or lost a standalone table.");
    var tail = new SourceSpan(last - 13, last + 4);
    Require(index.InlineIn(tail).Select(block => block.InlineSpan!.Value.Start).SequenceEqual(new long[] { last - 12, last - 6 }),
        "A query included a partially clipped formula or missed a complete formula.");
    Require(!index.InlineIn(new SourceSpan(last, last)).Any(), "An empty source span admitted a preview.");

    const string prose = "😀 $early$ aaa bbb $late$ tail\r\nnext";
    using var wrappedEditor = new EditorBuffer(Encoding.UTF8.GetBytes(prose));
    using var wrappedSource = wrappedEditor.Capture();
    var seam = prose.IndexOf("bbb", StringComparison.Ordinal);
    var wrapped = TextWindow.Load(wrappedSource, 0, 1).Wrap(line => line.Contains("$late$") ? [seam] : [], 2);
    var continuation = new SourceSpan(wrapped.Source(wrapped.Text.IndexOf('\n') + 1),
        wrapped.Source(wrapped.Text.LastIndexOf('\n')));
    var wrappedIndex = new MarkdownPreviewIndex(wrappedSource.ReadMarkdownBlocks(includeInline: true));
    Require(wrappedIndex.InlineIn(continuation).Single().Equation == "late", "A wrap seam did not map back to authored source.");
    Console.WriteLine("WinForms viewport index selected two complete spans from 60,000 formulas and mapped a CRLF wrap seam.");
}

if (args.SequenceEqual(["--markdown-only"]))
{
    const string markdownSource = "Heading 😀\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 2 |\r\n\r\n$$\r\nx^2\r\n$$\r\n";
    using var document = new EditorBuffer(Encoding.UTF8.GetBytes(markdownSource));
    using var captured = document.Capture();
    var blocks = captured.ReadMarkdownBlocks();
    Require(blocks.Length == 2 && blocks[0] is { First: 2, End: 5, Rows: { Length: 2 } } &&
        blocks[0].Rows![1][0].Text == "Oslo", "The managed index lost the table's rows.");
    Require(blocks[1] is { First: 6, End: 9, Equation: "x^2" }, "The managed index lost the equation's rows.");
    Require(captured.Read(new SourceSpan(0, captured.Length)) == markdownSource, "Indexing mutated the authored source.");
    const string inlineSource = "Around 😀 $x^2$ and $y_1$ remains.\r\n";
    using var inlineDocument = new EditorBuffer(Encoding.UTF8.GetBytes(inlineSource));
    using var inlineSnapshot = inlineDocument.Capture();
    var inline = inlineSnapshot.ReadMarkdownBlocks(includeInline: true);
    Require(inline.Length == 2 && inline[0].First == inline[1].First &&
        inline[0].InlineSpan is { } first && inlineSnapshot.Read(first) == "$x^2$" &&
        inline[1].InlineSpan is { } second && inlineSnapshot.Read(second) == "$y_1$" &&
        (first.Start, second.Start) == (inlineSource.IndexOf("$x^2$", StringComparison.Ordinal),
            inlineSource.IndexOf("$y_1$", StringComparison.Ordinal)),
        "Inline formulas lost their separate source spans after a supplementary character.");
    var editable = blocks[0].Rows![1][0];
    foreach (var invalid in new[] { "", " padded", "a|b", "a\r\nb", "**markup**", "\ud800" })
        Require(!document.ReplaceMarkdownCell(captured, editable, invalid), "Markup or invalid text changed the cell.");
    var incorrect = editable with { Text = "different" };
    Require(!document.ReplaceMarkdownCell(captured, incorrect, "Lyon"), "A cell with different captured text was replaced.");
    Require(document.ReplaceMarkdownCell(captured, editable, "Lyon 🦔"), "A literal Unicode cell edit was refused.");
    Require(!document.ReplaceMarkdownCell(captured, editable, "stale"), "An obsolete cell edit changed the newer draft.");
    using var updated = document.Capture();
    Require(updated.Read(new SourceSpan(0, updated.Length)) == markdownSource.Replace("Oslo", "Lyon 🦔", StringComparison.Ordinal),
        "A managed cell edit changed neighboring source bytes.");
    var tableHistory = new EditHistory();
    tableHistory.Record(editable.Span!.Value.Start, editable.Text, "Lyon 🦔", new SourceSpan(0, 0), new SourceSpan(0, 0));
    Require(tableHistory.Replay(document, updated, undo: true, out _), "Undo refused the exact cell edit.");
    using var restoredTable = document.Capture();
    Require(restoredTable.Read(new SourceSpan(0, restoredTable.Length)) == markdownSource, "Undo did not restore the exact table bytes.");
    Console.WriteLine("Read revision-relative table and equation rows across the WinForms Rust ABI.");
    return;
}

using var buffer = new EditorBuffer(Encoding.UTF8.GetBytes("A😀\r\nnext\0\rline\r\n"));
using var original = buffer.Capture();
var view = TextWindow.Load(original, 0, original.Lines - 1);
Require(view.Text == "A😀\nnext␀␍line\n", "Unexpected projection of control characters.");
Require(view.Source(3) == 3 && view.Source(4) == 5 && view.Local(4) is null,
    "The interior CRLF boundary must have no native position.");
Require(!buffer.Replace(original, new SourceSpan(1, 2), "x"), "An emoji boundary was split.");
Require(!buffer.Replace(original, new SourceSpan(1, 3), "\ud800"), "Lossy UTF-16 reached the source.");
var edit = TextEdit.Find(view.Text, "A🐾\n\nnext␀␍line\n", null);
var span = new SourceSpan(view.Source(edit.Before.Start), view.Source(edit.Before.End));
Require(buffer.Replace(original, span, view.SourceReplacement(edit.Text)), "A valid edit was refused.");
using var changed = buffer.Capture();
Require(changed.Read(new SourceSpan(0, changed.Length)) == "A🐾\r\n\r\nnext\0\rline\r\n",
    "The edit changed unrelated source or line endings.");
Require(!buffer.Replace(original, new SourceSpan(0, 0), "stale"), "A stale snapshot was accepted.");
Require(original.Read(new SourceSpan(0, 5)) == "A😀\r\n", "An older snapshot lost readable bytes.");
var history = new EditHistory();
var inserted = view.SourceReplacement(edit.Text);
var beforeSelection = new SourceSpan(1, 3);
var afterSelection = new SourceSpan(span.Start + inserted.Length, span.Start + inserted.Length);
history.Record(span.Start, original.Read(span)!, inserted, beforeSelection, afterSelection);
var written = new SourceSpan(span.Start, span.Start + inserted.Length);
Require(buffer.Replace(changed, written, inserted), "The fixture could not supersede the snapshot with identical text.");
Require(!history.Replay(buffer, changed, undo: true, out _) && history.Available(undo: true),
    "Stale history changed the source or moved the history cursor.");
using var current = buffer.Capture();
Require(history.Replay(buffer, current, undo: true, out var undoSelection, out var undoEdit) &&
    undoSelection == beforeSelection && undoEdit == (written, original.Read(span), null),
    "Undo did not recover the authored selection and workspace replacement.");
using var undone = buffer.Capture();
Require(undone.Read(new SourceSpan(0, undone.Length)) == "A😀\r\nnext\0\rline\r\n",
    "Undo changed the source bytes.");
Require(history.Replay(buffer, undone, undo: false, out var redoSelection, out var redoEdit) &&
    redoSelection == afterSelection && redoEdit == (span, inserted, null),
    "Redo did not recover the edit, caret, and workspace replacement.");
using var redone = buffer.Capture();
Require(redone.Read(new SourceSpan(0, redone.Length)) == changed.Read(new SourceSpan(0, changed.Length)),
    "Redo did not restore the exact CRLF draft.");
Require(history.Replay(buffer, redone, undo: true, out _), "Second undo failed.");
history.Record(0, "A", "B", new SourceSpan(0, 1), new SourceSpan(1, 1));
Require(!history.Available(undo: false), "A new edit retained the obsolete redo branch.");
history.Clear();
Require(!history.Available(undo: true) && !history.Available(undo: false),
    "A full workspace replacement retained local undo or redo.");
Require(TextEdit.Find("aaaa", "aaaaa", new LocalSpan(1, 1)).Before == new LocalSpan(1, 1),
    "An edit to repeated text moved away from the native selection.");

var prefix = new string('a', 32_767);
foreach (var ending in new[] { "😀\nlast", "\r\nlast" })
{
    using var capped = new EditorBuffer(Encoding.UTF8.GetBytes(prefix + ending));
    using var full = capped.Capture();
    Require(TextWindow.Load(full, 0, 1).Text == prefix,
        "The bounded window split an emoji or a CRLF sequence.");
}

var longPrefix = new string('a', 65_536);
var longRow = longPrefix + "😀 marker " + new string('b', 45_000) + " tail";
using var oversized = new EditorBuffer(Encoding.UTF8.GetBytes(longRow + "\r\nnext\r\n"));
using var oversizedSource = oversized.Capture();
var initialSlice = TextWindow.Load(oversizedSource, 0, 2);
Require(initialSlice.First == 0 && initialSlice.Last == 0 && initialSlice.End == TextWindow.Limit,
    "A bounded window claimed it contained lines after an oversized row.");
var selectedAll = new SourceSpan(0, oversizedSource.Length);
Require(initialSlice.Project(selectedAll) == new LocalSpan(0, initialSlice.Text.Length),
    "A full document selection did not cover the mounted source slice.");
var deep = TextWindow.AtOffset(oversizedSource, 0, longPrefix.Length);
Require(deep.Local(longPrefix.Length) is int offset && deep.Source(offset) == longPrefix.Length &&
        deep.Text.Length <= TextWindow.Limit && deep.Text.Contains("😀 marker") &&
        deep.SourceReplacement("\n") == "\r\n",
    "A deep window lost the source boundary or the clipped CRLF policy.");
var scalarStart = TextWindow.Load(oversizedSource, 0, 0, longPrefix.Length + 1);
Require(scalarStart.Start == longPrefix.Length && scalarStart.Text.StartsWith("😀") &&
        scalarStart.Local(longPrefix.Length + 1) is null,
    "A slice began in the middle of a source emoji.");
var endOfLongRow = TextWindow.ContentEnd(oversizedSource, oversizedSource.Line(0)!.Value);
var tailSlice = TextWindow.AtOffset(oversizedSource, 0, endOfLongRow);
Require(endOfLongRow == longRow.Length && tailSlice.Local(endOfLongRow) is int endColumn &&
        tailSlice.Text[endColumn..] == "\n" && tailSlice.End == longRow.Length + 2 &&
        tailSlice.Local(longRow.Length + 1) is null,
    "The end-of-line window did not preserve the CRLF seam.");
Require(deep.BoundaryTarget(oversizedSource, longPrefix.Length, LineMotion.End) == longRow.Length &&
        tailSlice.BoundaryTarget(oversizedSource, longRow.Length, LineMotion.Start) == 0 &&
        deep.BoundaryTarget(oversizedSource, longPrefix.Length, LineMotion.Right) is null,
    "Line navigation failed to delegate ordinary positions or reach authored boundaries.");
var beforeEmoji = TextWindow.Load(oversizedSource, 0, 0, longPrefix.Length - TextWindow.Limit);
var afterEmoji = TextWindow.Load(oversizedSource, 0, 0, longPrefix.Length + 2);
Require(beforeEmoji.BoundaryTarget(oversizedSource, beforeEmoji.End, LineMotion.Right) == longPrefix.Length + 2 &&
        afterEmoji.BoundaryTarget(oversizedSource, afterEmoji.Start, LineMotion.Left) == longPrefix.Length,
    "Crossing a source window stepped into a surrogate pair.");
var whole = oversizedSource.Read(selectedAll)!;
Require(TextEdit.CommittedCharacter(oversizedSource, 0, '\r', null) == "\r\n" &&
        TextEdit.CommittedCharacter(oversizedSource, 0, '\t', null) == "\t" &&
        TextEdit.CommittedCharacter(oversizedSource, 0, '\uDE00', '\uD83D') == "😀" &&
        TextEdit.CommittedCharacter(oversizedSource, 0, '\uDE00', null) is null &&
        TextEdit.CommittedCharacter(oversizedSource, 0, '\uD83D', null) is null,
    "Committed keyboard input lost the authored newline style or accepted a partial surrogate.");
var wholeHistory = new EditHistory();
const string pasted = "replacement😀\r\n";
Require(oversized.Replace(oversizedSource, selectedAll, pasted), "A guarded whole-document replacement failed.");
wholeHistory.Record(0, whole, pasted, selectedAll, new SourceSpan(pasted.Length, pasted.Length));
using var replacedWhole = oversized.Capture();
Require(replacedWhole.Read(new SourceSpan(0, replacedWhole.Length)) == pasted,
    "Whole-document replacement changed pasted bytes.");
Require(wholeHistory.Replay(oversized, replacedWhole, undo: true, out var restoredWhole) && restoredWhole == selectedAll,
    "Whole-document Undo lost the selection.");
using var reloadedWhole = oversized.Capture();
Require(reloadedWhole.Read(restoredWhole.Range) == whole,
    "Undo of the whole-document replacement changed source bytes.");

var fixture = File.ReadAllText(args.Single());
var source = string.Concat(Enumerable.Repeat(fixture, 128)) + "\nWindows workload end";
using var large = new EditorBuffer(Encoding.UTF8.GetBytes(source));
using var tail = large.Capture();
var tailView = TextWindow.Load(tail, tail.Lines - 25, tail.Lines - 1);
Require(tailView.Text.Length < 32_768 && tailView.Text.EndsWith("Windows workload end", StringComparison.Ordinal),
    "The bridge loaded more than a bounded tail window.");
Require(tailView.Project(new SourceSpan(0, tail.Length)) == new LocalSpan(0, tailView.Text.Length) &&
        tailView.Project(new SourceSpan(0, 0)) == default,
    "Selection projection lost the mounted intersection after a distant jump.");
var last = tail.Line(tail.Lines - 1)!.Value;
var tailHistory = new EditHistory();
var tailStart = new SourceSpan(last.Start, last.Start);
var tailCaret = new SourceSpan(last.Start + 2, last.Start + 2);
Require(large.Replace(tail, tailStart, "xy"), "Tail insertion failed.");
tailHistory.Record(last.Start, "", "xy", tailStart, tailCaret);
using var final = large.Capture();
Require(final.Read(final.Line(final.Lines - 1)!.Value) == "xyWindows workload end",
    "The source tail did not receive the new characters.");
Require(!TextWindow.Load(final, 0, 40).Text.Contains("Windows workload end", StringComparison.Ordinal),
    "The head window also represented the tail.");
Require(tailHistory.Replay(large, final, undo: true, out var restoredTail) && restoredTail == tailStart,
    "The head window lost the tail undo or caret.");
using var unchangedTail = large.Capture();
Require(unchangedTail.Read(unchangedTail.Line(unchangedTail.Lines - 1)!.Value) == "Windows workload end",
    "Undo changed the wrong window.");
Require(tailHistory.Replay(large, unchangedTail, undo: false, out var restoredEdit) && restoredEdit == tailCaret,
    "The head window lost the tail redo or caret.");
using var redoneTail = large.Capture();
Require(redoneTail.Read(redoneTail.Line(redoneTail.Lines - 1)!.Value) == "xyWindows workload end",
    "Redo missed the tail edit.");
Console.WriteLine($"WinForms bridge passed Unicode, CRLF, stale history, and undo and redo across windows in a {Encoding.UTF8.GetByteCount(source)}-byte draft.");

sealed class RoomPeer(uint id, byte[]? saved = null) : IDisposable
{
    private readonly EditorBuffer buffer = new(id, saved);
    private readonly object gate = new();
    private event Action<byte[]>? Updated;
    private bool admitted;
    private volatile ReplicaRoomState state;
    private byte[]? caret;
    private IReadOnlyDictionary<uint, byte[]> peerCarets = new Dictionary<uint, byte[]>();
    private RoomPresence? presence;
    internal ReplicaRoomState State => state;
    internal bool HasPreview { get { lock (gate) return buffer.HasSavedPreview; } }

    internal string Text
    {
        get { lock (gate) { using var source = buffer.Capture(); return source.Read(new SourceSpan(0, source.Length))!; } }
    }
    internal bool CanUndo { get { lock (gate) return buffer.CanReplay(undo: true); } }

    internal void PlaceCaret(long offset)
    {
        lock (gate)
        {
            using var source = buffer.Capture();
            caret = buffer.Anchor(source, offset, right: true) ?? throw new InvalidOperationException("Cannot anchor the fixture caret.");
        }
    }

    internal long? PeerCaret(uint actor)
    {
        lock (gate) return peerCarets.TryGetValue(actor, out var position) ? buffer.Resolve(position) : null;
    }

    internal void Insert(long offset, string text)
    {
        lock (gate)
        {
            using var source = buffer.Capture();
            if (!buffer.Replace(source, new SourceSpan(offset, offset), text, out var update) || update is not { Length: > 0 })
                throw new InvalidOperationException("The fixture edit was refused.");
            Updated?.Invoke(update);
        }
    }

    internal void Replay(bool undo)
    {
        lock (gate)
        {
            var before = Text;
            var edits = new List<ReplicaSourceEdit>();
            if (buffer.Replay(undo, edits) is not { Length: > 0 } update)
                throw new InvalidOperationException("The fixture history was refused.");
            CheckEdits(before, edits);
            Updated?.Invoke(update);
        }
    }

    private void CheckEdits(string before, List<ReplicaSourceEdit> edits)
    {
        var text = new StringBuilder(before);
        foreach (var edit in edits)
        {
            text.Remove(checked((int)edit.Start), checked((int)(edit.End - edit.Start)));
            text.Insert(checked((int)edit.Start), edit.Text);
        }
        if (text.ToString() != Text) throw new InvalidOperationException("Ordered room edits did not reconstruct the source.");
    }

    private ReplicaMergeResult Merge(byte[] update)
    {
        lock (gate)
        {
            List<ReplicaSourceEdit>? edits = buffer.HasSavedPreview ? null : [];
            var before = edits is null ? "" : Text;
            var result = buffer.Merge(update, edits);
            if (edits is not null) CheckEdits(before, edits);
            return result switch
            {
                1 => ReplicaMergeResult.Applied,
                0 => ReplicaMergeResult.Unchanged,
                _ => ReplicaMergeResult.Refused
            };
        }
    }

    internal Task Connect(Uri address, CancellationToken token, Func<CancellationToken, Task<bool>>? authorize = null)
    {
        presence ??= new RoomPresence(id, () => { lock (gate) return caret; },
            positions => { lock (gate) peerCarets = positions; });
        var room = new RoomConnection(address,
            () => { lock (gate) return buffer.StateVector(); },
            vector => { lock (gate) return buffer.UpdateSince(vector); },
            Merge,
            handler => { lock (gate) Updated += handler; },
            handler => { lock (gate) Updated -= handler; }, presence);
        return room.RunAsync(admitted, next =>
        {
            if (next == ReplicaRoomState.Synced) admitted = true;
            state = next;
        }, token, () => { lock (gate) return buffer.AdmitSavedPreview(); }, authorize);
    }

    public void Dispose() => buffer.Dispose();
}
</winhost:copy>

<winhost:file path="crates/hick-editor/examples/windows/control/NativeBuffer.cs"><winhost:paste select="#editor-windows-snapshot"/><winhost:paste select="#editor-windows-ffi"/><winhost:paste select="#editor-windows-history"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/control/TextWindow.cs"><winhost:paste select="#editor-windows-source-window"/><winhost:paste select="#editor-windows-edit-range"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/control/HickoryEditor.cs"><winhost:paste select="#editor-windows-mount"/><winhost:paste select="#editor-windows-room-entry"/><winhost:paste select="#editor-windows-markdown"/><winhost:paste select="#editor-windows-scroll"/><winhost:paste select="#editor-windows-commit"/><winhost:paste select="#editor-windows-native-input"/><winhost:paste select="#editor-windows-katex-host"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/control/RoomConnection.cs"><winhost:paste select="#editor-windows-room-transport"/><winhost:paste select="#editor-windows-room-presence"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/control/equation-preview.html"><winhost:paste select="#editor-windows-katex-page"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/control/Hickory.Editor.WinForms.csproj"><winhost:paste select="#editor-windows-library-project"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/verify/Verify.csproj"><winhost:paste select="#editor-windows-replay-project"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/verify/Program.cs"><winhost:paste select="#editor-windows-replay"/><winhost:paste select="#editor-winforms-room-reconnect"/><winhost:paste select="#editor-windows-large-test"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/model/Model.csproj"><winhost:paste select="#editor-windows-model-project"/></winhost:file>
<winhost:file path="crates/hick-editor/examples/windows/model/Program.cs"><winhost:paste select="#editor-windows-model-tests"/></winhost:file>

Run from a Windows developer terminal with the .NET 10 SDK and Rust. Use a
signed-in desktop for the screenshot and key replay.

```powershell
cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type cdylib
dotnet build crates/hick-editor/examples/windows/verify/Verify.csproj --artifacts-path target/editor-win -p:HickEditorNative="$PWD/target/release/hick_editor.dll"
dotnet target/editor-win/bin/Verify/debug/Verify.dll examples/projects/blazor-todos/README.md target/editor-win/capture
```

Run the timed profile once per backend and workload on the same signed-in
desktop. Give each process its own output folder. The process uses the
clipboard for final Rust verification, so use the test desktop's clipboard.

```powershell
$verifier = "target/editor-win/bin/Verify/debug/Verify.dll"
$readme = "examples/projects/blazor-todos/README.md"
foreach ($backend in "stock", "rust") {
    foreach ($workload in "blazor", "blazor128", "crlf", "unicode") {
        dotnet $verifier --measure $readme $workload $backend "target/editor-win/$backend-$workload"
        Write-Output "$backend $workload exit $LASTEXITCODE"
    }
}
```

A completed run writes a `verified` receipt after the exact-source or
stock-projection check and a screenshot. The JSON lines include all 24
samples per operation and the peak process working set before final
verification. The stock vertical pan uses RichEdit line scrolling and the
Rust vertical pan uses source lines. The oversized Unicode workload pans
horizontally. Timings include synchronous repaint through WinForms. Record
the measured phase and elapsed time if a run has to be terminated.

Run `Verify.dll --workspace-source-only` on that desktop to check native edits,
Undo, Redo, and a guarded source replacement across viewport windows.
Run `Verify.dll --find-only examples/projects/blazor-todos/README.md` to
drive native Find, Find Next, replacement, and Undo on the expanded fixture.
The headless model accepts the same flag and checks exact UTF-16 ranges,
wrapping Previous, overlapping matches, and cancellation against Rust.

For the headless model on macOS, build the same Rust target for the local
architecture. Run the managed test with its dynamic library visible.

```sh
cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type cdylib
DYLD_LIBRARY_PATH="$PWD/target/release" dotnet run --project crates/hick-editor/examples/windows/model/Model.csproj --artifacts-path target/editor-win -- examples/projects/blazor-todos/README.md
```

The default profile is unwrapped. The desktop replay visits and edits
the authored end of an oversized line, then returns to the beginning.
The same desktop fixture checks whole-document Select All, keyboard and
clipboard replacements, Delete, and Undo across native windows. Native IME
composition over a document-wide selection, scrollbar travel across an
oversized line and integration into Windows Simple remain open.

Run `Verify.dll --wrap-only examples/projects/blazor-todos/README.md` on a
Windows desktop to exercise the native wrapping profile. Run the managed
model with `--wrap-only` followed by the same fixture path to check the Rust
ABI and source mapping independently of Windows.
Run `--code-context-only` in either driver to exercise a 36,000-line code region.
The managed model verifies a distant delimiter edit and exact source mapping.
The mounted Windows replay checks the reflow and RichEdit caret.
Run `Verify.dll --composition-only` to replay RichEdit composition boundaries
and candidate changes over a selected emoji. Check the unchanged source
during the mark, exact CRLF after commit, and a single Undo in both wrap modes.

For live replicas, add `collaboration` to the Rust feature list and run
`Verify.dll --replicas-only`. The native fixture merges a peer edit between
two locally inserted characters. It checks RichEdit's Undo and Redo commands,
the read-only guard and both wrapping profiles. The managed model accepts
the same flag and checks the update packets, exact CRLF and relative anchors.
Run the managed model with `--room-only ws://127.0.0.1:PORT/api/ws?doc=doc:ID`
against a disposable Hickory room seeded with `one 😀` and `second café`,
both terminated by CRLF. It uses the same transport as the mounted control
and checks exact preview admission, a stale preview, online Undo and Redo
and an offline edit. The same replay checks relative peer carets, departure
and republishing after reconnect.
Run `Verify.exe --room-preview` with the same endpoint on Windows to check
that RichEdit keeps its rendered text and caret through the handoff.
Run `Verify.exe --room-reconnect ENDPOINT NEW_OUTPUT_DIRECTORY` on the signed-in
Windows desktop against a fresh room with the same CRLF seed. The witness
appends milestones as they happen and writes the converged source and
two viewport images after the recovered Undo and Redo. The room also
persists its edits to the disposable workspace file.

</winhost:doc>
