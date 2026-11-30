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
