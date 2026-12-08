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
