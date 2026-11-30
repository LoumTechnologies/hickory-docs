import argparse
import asyncio
from contextlib import suppress
import json
import os
from pathlib import Path
import tempfile
import urllib.request


class RoomProxy:
    def __init__(self, upstream):
        self.upstream = upstream
        self.clients = set()
        self.blocked = False
        self.refused = asyncio.Event()

    async def connect(self, reader, writer):
        if self.blocked:
            writer.close()
            self.refused.set()
            return
        self.clients.add(writer)
        upstream_writer = None
        try:
            headers = await reader.readuntil(b"\r\n\r\n")
            upstream_reader, upstream_writer = await asyncio.open_connection("127.0.0.1", self.upstream)
            # Keep the disposable workspace server's Host check in force.
            host = f"Host: 127.0.0.1:{self.upstream}".encode()
            upstream_writer.write(b"\r\n".join(
                host if line.partition(b":")[0].lower() == b"host" else line
                for line in headers.split(b"\r\n")
            ))
            await upstream_writer.drain()
            tasks = [
                asyncio.create_task(self.forward(reader, upstream_writer)),
                asyncio.create_task(self.forward(upstream_reader, writer)),
            ]
            try:
                await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
            finally:
                for task in tasks:
                    task.cancel()
                await asyncio.gather(*tasks, return_exceptions=True)
        except (ConnectionError, asyncio.IncompleteReadError):
            pass
        finally:
            self.clients.discard(writer)
            for stream in (writer, upstream_writer):
                if stream:
                    stream.close()
                    with suppress(ConnectionError):
                        await stream.wait_closed()

    async def forward(self, inbound, outbound):
        while data := await inbound.read(65536):
            if not self.blocked:
                outbound.write(data)
                await outbound.drain()

    def interrupt(self, fault):
        self.blocked = True
        if fault == "disconnect":
            for writer in list(self.clients):
                writer.transport.abort()


async def host_port(process):
    while line := await process.stdout.readline():
        if line.startswith(b"HICKORY_SIMPLE_PORT "):
            return int(line.split()[1])
    raise RuntimeError("The workspace host did not report a port")


def room_entry(port):
    with urllib.request.urlopen(f"http://127.0.0.1:{port}/api/files", timeout=2) as response:
        listing = json.load(response)
    return next((item["doc_id"] for item in listing["tree"] if item["path"] == "room.md"), None)


async def wait_for_room(port):
    while True:
        try:
            if entry := await asyncio.to_thread(room_entry, port):
                return entry
        except OSError:
            pass
        await asyncio.sleep(0.1)


async def wait_for_marker(path, process):
    while not path.is_file():
        if process.returncode is not None:
            raise RuntimeError(f"The GTK replay exited before {path.name}")
        await asyncio.sleep(0.025)


async def stop(process):
    if process.returncode is None:
        process.terminate()
        try:
            await asyncio.wait_for(process.wait(), 5)
        except asyncio.TimeoutError:
            process.kill()
            await process.wait()


async def replay(host_path, editor_path, fault, directory):
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    document.write_bytes("one 😀\r\nsecond line\r\n".encode())
    env = {**os.environ, "HICKORY_STATE_DIR": str(directory / "state")}
    host = await asyncio.create_subprocess_exec(
        host_path, "--workspace-host", str(workspace), "0", env=env,
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE,
    )
    try:
        port = await asyncio.wait_for(host_port(host), 20)
        entry = await asyncio.wait_for(wait_for_room(port), 20)
        route = f"/api/ws?doc=doc:{entry}"
        direct = f"ws://127.0.0.1:{port}{route}"
        proxy = RoomProxy(port)
        server = await asyncio.start_server(proxy.connect, "127.0.0.1", 0)
        async with server:
            proxy_port = server.sockets[0].getsockname()[1]
            peer = await asyncio.create_subprocess_exec(
                editor_path, "--room-drop-only", direct, f"ws://127.0.0.1:{proxy_port}{route}",
                str(directory), env=env,
            )
            try:
                await asyncio.wait_for(wait_for_marker(directory / "cut-socket", peer), 18)
                proxy.interrupt(fault)
                await asyncio.wait_for(wait_for_marker(directory / "offline-edits", peer), 35)
                await asyncio.wait_for(proxy.refused.wait(), 5)
                proxy.blocked = False
                if await asyncio.wait_for(peer.wait(), 28):
                    raise RuntimeError("The GTK room replay failed")
            finally:
                await stop(peer)
        expected = "Offline one 😀\r\nsecond line\r\n".encode()
        for _ in range(120):
            if document.read_bytes() == expected:
                print(f"Verified automatic recovery after {fault} and exact persisted Unicode and CRLF.")
                return
            await asyncio.sleep(0.1)
        raise RuntimeError("The workspace server did not persist the exact merged source")
    finally:
        await stop(host)


def main():
    parser = argparse.ArgumentParser(description="Replay automatic GTK room recovery against a local Hickory host.")
    parser.add_argument("host", type=Path)
    parser.add_argument("editor", type=Path)
    parser.add_argument("--fault", choices=("disconnect", "silent"), default="disconnect")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="hickory-gtk-room-") as path:
        asyncio.run(replay(args.host.resolve(), args.editor.resolve(), args.fault, Path(path)))


if __name__ == "__main__":
    main()
