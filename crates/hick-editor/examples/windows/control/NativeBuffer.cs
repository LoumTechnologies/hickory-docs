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
