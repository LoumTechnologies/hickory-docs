import argparse
import asyncio
from contextlib import suppress
import json
import os
import signal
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


async def wait_for_marker(path, processes):
    while not path.is_file():
        if any(process.returncode is not None for process in processes):
            raise RuntimeError(f"An editor replay process exited before {path.name}")
        await asyncio.sleep(0.025)


async def stop(process):
    if process.returncode is None:
        process.terminate()
        try:
            await asyncio.wait_for(process.wait(), 5)
        except asyncio.TimeoutError:
            process.kill()
            await process.wait()


async def successful_exit(process):
    status = await process.wait()
    if status:
        raise RuntimeError(f"Editor replay process {process.pid} exited with status {status}")
    return status


async def replay(host_path, editor_path, fault, directory, separate_processes=False, frontend="gtk"):
    # A terminated driver must still run the finally blocks that reap native
    # actors and the disposable host; default SIGTERM skips Python cleanup.
    if os.name == "posix":
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, asyncio.current_task().cancel)
    (directory / "driver.json").write_text(json.dumps({
        "pid": os.getpid(), "processGroup": os.getpgid(0) if os.name == "posix" else None,
        "session": os.getsid(0) if os.name == "posix" else None,
    }, indent=2) + "\n")
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    document.write_bytes("one 😀\r\nsecond line\r\n".encode())
    env = {**os.environ, "HICKORY_STATE_DIR": str(directory / "state")}
    host = await asyncio.create_subprocess_exec(
        host_path, "--workspace-host", str(workspace), "0", env=env,
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, start_new_session=True,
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
            peers, logs = [], []
            try:
                proxied = f"ws://127.0.0.1:{proxy_port}{route}"
                commands = ([
                    [editor_path, "--room-process", "first", proxied, str(directory)],
                    [editor_path, "--room-process", "second", direct, str(directory)],
                ] if separate_processes else [[editor_path, "--room-drop-only", direct, proxied, str(directory)]])
                for number, command in enumerate(commands):
                    log = (directory / f"peer-{number}.log").open("wb")
                    logs.append(log)
                    peers.append(await asyncio.create_subprocess_exec(*command, env=env, stdout=log, stderr=log,
                                                                      start_new_session=True))
                await asyncio.wait_for(wait_for_marker(directory / "cut-socket", peers), 18)
                proxy.interrupt(fault)
                await asyncio.wait_for(wait_for_marker(directory / "offline-edits", peers), 35)
                await asyncio.wait_for(proxy.refused.wait(), 5)
                proxy.blocked = False
                statuses = await asyncio.wait_for(asyncio.gather(*(successful_exit(peer) for peer in peers)), 45)
                if any(statuses):
                    raise RuntimeError(f"The GTK room replay failed; inspect peer logs in {directory}")
            finally:
                for peer in peers:
                    await stop(peer)
                for log in logs:
                    log.close()
                (directory / "processes.json").write_text(json.dumps({
                    "frontend": frontend, "separateProcesses": separate_processes, "fault": fault,
                    "commands": [[str(value) for value in command] for command in commands],
                    "processes": [{"pid": peer.pid, "status": peer.returncode} for peer in peers],
                }, indent=2) + "\n")
                for number, peer in enumerate(peers):
                    if peer.returncode:
                        print((directory / f"peer-{number}.log").read_text(errors="replace")[-8192:])
        expected = "Offline one 😀\r\nsecond line\r\n".encode()
        for _ in range(120):
            if document.read_bytes() == expected:
                print(f"Verified {frontend} automatic recovery after {fault} and exact persisted Unicode and CRLF.")
                return
            await asyncio.sleep(0.1)
        raise RuntimeError("The workspace server did not persist the exact merged source")
    finally:
        await stop(host)



async def replay_whole_composition(host_path, editor_path, directory):
    """Exercise the real room's Busy retry queue through a virtualized IM draft."""
    if os.name == "posix":
        asyncio.get_running_loop().add_signal_handler(signal.SIGTERM, asyncio.current_task().cancel)
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    source = ("row café 🐝 e\u0301 0123456789\r\n" * 1200).encode()
    document.write_bytes(source)
    env = {**os.environ, "HICKORY_STATE_DIR": str(directory / "state")}
    with (directory / "host.log").open("wb") as host_log, (directory / "editor.log").open("wb") as editor_log:
        host = await asyncio.create_subprocess_exec(host_path, "--workspace-host", str(workspace), "0", env=env,
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=host_log, start_new_session=True)
        editor = None
        try:
            port = await asyncio.wait_for(host_port(host), 20)
            entry = await asyncio.wait_for(wait_for_room(port), 20)
            endpoint = f"ws://127.0.0.1:{port}/api/ws?doc=doc:{entry}"
            command = [str(editor_path), "--whole-composing-room-only", endpoint, str(directory / "native"), str(document)]
            editor = await asyncio.create_subprocess_exec(*command, env=env, stdout=editor_log, stderr=editor_log,
                start_new_session=True)
            await asyncio.wait_for(successful_exit(editor), 90)
            if document.read_bytes() != source:
                raise RuntimeError("Whole-composition actor Undo did not persist the original CRLF source")
            print("Verified live GTK whole-source composition, deferred peer updates and persisted actor-local Undo.")
        finally:
            if editor is not None:
                await stop(editor)
            await stop(host)
            (directory / "processes.json").write_text(json.dumps({
                "host": {"pid": host.pid, "status": host.returncode},
                "editor": None if editor is None else {"pid": editor.pid, "status": editor.returncode},
                "command": command if editor is not None else None,
                "sourceBytes": len(source), "nativeTimeoutSeconds": 90,
            }, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description="Replay native editor room recovery against a local Hickory host.")
    parser.add_argument("host", type=Path)
    parser.add_argument("editor", type=Path)
    parser.add_argument("--fault", choices=("disconnect", "silent"), default="disconnect")
    parser.add_argument("--separate-processes", action="store_true",
                        help="Run one mounted editor per OS process and GTK event loop")
    parser.add_argument("--artifacts", type=Path, help="Retain synthetic workspace, peer logs and captures in a new directory")
    parser.add_argument("--frontend", choices=("gtk", "qt"), default="gtk",
                        help="Select native host for evidence; Qt requires separate processes")
    parser.add_argument("--whole-composition", action="store_true",
                        help="Check whole-source IM commit/cancel and actor Undo through two GTK room views")
    args = parser.parse_args()
    if args.whole_composition:
        if args.frontend != "gtk" or args.separate_processes or args.artifacts is None:
            parser.error("--whole-composition requires GTK and --artifacts, with two views in one process")
        args.artifacts.mkdir()
        asyncio.run(replay_whole_composition(args.host.resolve(), args.editor.resolve(), args.artifacts.resolve()))
        return
    if args.frontend == "qt" and not args.separate_processes:
        parser.error("Qt replay requires --separate-processes")
    if args.artifacts:
        args.artifacts.mkdir()
        asyncio.run(replay(args.host.resolve(), args.editor.resolve(), args.fault,
                           args.artifacts.resolve(), args.separate_processes, args.frontend))
    else:
        with tempfile.TemporaryDirectory(prefix="hickory-gtk-room-") as path:
            asyncio.run(replay(args.host.resolve(), args.editor.resolve(), args.fault,
                               Path(path), args.separate_processes, args.frontend))


if __name__ == "__main__":
    main()
