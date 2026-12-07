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
