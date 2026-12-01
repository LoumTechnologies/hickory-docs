"""Observe real IBus preedit while two native processes exchange real room updates."""
import json
import os
from pathlib import Path
import selectors
import subprocess
import time
import urllib.request

SOURCE = "one café 🐝 with alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda.\r\nsecond line\r\n"


def room_endpoint(host, log, until):
    with selectors.DefaultSelector() as selector:
        selector.register(host.stdout, selectors.EVENT_READ)
        deadline = time.monotonic() + 20
        while time.monotonic() < deadline:
            if not selector.select(0.1):
                if host.poll() is not None:
                    raise RuntimeError("IME workspace host exited before publishing its port")
                continue
            line = host.stdout.readline()
            log.write(line)
            log.flush()
            if line.startswith(b"HICKORY_SIMPLE_PORT "):
                port = int(line.split()[1])
                def registered():
                    try:
                        with urllib.request.urlopen(f"http://127.0.0.1:{port}/api/files", timeout=2) as response:
                            files = json.load(response)
                        return next((item["doc_id"] for item in files["tree"] if item["path"] == "room.md"), None)
                    except OSError:
                        return None
                entry = until(registered, host, "IME room was not registered by the live workspace host", 20)
                return f"ws://127.0.0.1:{port}/api/ws?doc=doc:{entry}"
    raise TimeoutError("IME workspace host did not publish its port")


class Client:
    def __init__(self, args, profile, directory, endpoint, actor, until, stop):
        self.directory, self.until, self.stop, self.serial = directory, until, stop, 0
        self.frontend = args.frontend
        self.log = directory.with_suffix(".log").open("wb")
        self.process = subprocess.Popen([str(args.editor), "--ime-room-client", profile,
            str(directory), endpoint, str(actor)], stdout=self.log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            until(lambda: (directory / "ready.json").exists(), self.process, "Native IME room client did not mount", 30)
            self.info = json.loads((directory / "ready.json").read_text())
        except BaseException:
            self.close()
            raise

    def command(self, action="snapshot"):
        self.serial += 1
        temporary = self.directory / "command.tmp"
        if self.frontend == "gtk":
            temporary.write_text(f"[command]\nserial={self.serial}\naction={action}\n")
            temporary.replace(self.directory / "command.ini")
        else:
            temporary.write_text(json.dumps({"serial": self.serial, "action": action}))
            temporary.replace(self.directory / "command.json")
        if action == "quit":
            return
        state = self.directory / f"state-{self.serial}.json"
        self.until(state.exists, self.process, "Native IME room did not acknowledge command")
        return json.loads(state.read_text())

    def wait(self, predicate, label):
        def read():
            state = self.command()
            (self.directory / "last-state.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
            return state if predicate(state) else None
        return self.until(read, self.process, label)

    def close(self):
        self.stop(self.process)
        self.log.close()


def key(sequence):
    subprocess.run(["xdotool", "key", "--clearmodifiers", sequence], check=True)


def units(text):
    return len(text.encode("utf-16-le")) // 2

def replay_room(args, bus, until, stop, profile, scenario, disconnected):
    directory = args.output / f"room-{profile}-{scenario}-{'reconnect' if disconnected else 'online'}"
    directory.mkdir()
    workspace = directory / "workspace"
    workspace.mkdir()
    document = workspace / "room.md"
    document.write_bytes(SOURCE.encode())
    clients = []
    with (directory / "host.log").open("wb") as log:
        host = subprocess.Popen([str(args.room_host), "--workspace-host", str(workspace), "0"],
            env={**os.environ, "HICKORY_STATE_DIR": str(directory / "host-state")}, stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=log, start_new_session=True)
        try:
            endpoint = room_endpoint(host, log, until)
            for actor, name, mode in [(10001, "first", profile), (10002, "second", "rust")]:
                clients.append(Client(args, mode, directory / name, endpoint, actor, until, stop))
            first, second = clients
            def presence(state, selected):
                if args.frontend == "gtk":
                    return state["peerSelection"] == selected
                return state["peerCaret"] == (None if selected is None else selected[1])
            assert first.process.pid != second.process.pid
            subprocess.run(["xdotool", "windowfocus", "--sync", str(first.info["window"])], check=True)
            first.command("select")
            first.wait(lambda state: state["focused"] and [state["anchor"], state["caret"]] == [4, 8], "IME actor did not retain focus and selection")
            second.wait(lambda state: presence(state, [4, 8]), "Peer never received original selected source")
            if profile != "rust":
                first.wait(lambda state: state["visualRows"] > state["logicalRows"], "Collaborative IME profile did not actually wrap")
            context = bus.current_input_context()
            assert context and bus.is_global_engine_enabled()
            raw_before = (args.output / "xinput.log").read_text().count("RawKeyPress") if args.anthy else 0
            candidate = "日本" if args.anthy else "🐝"
            if args.anthy:
                subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", "nihon"], check=True)
                phonetic = first.wait(lambda state: state["events"] and state["events"][-1]["preedit"] in ["にほn", "にほん"], "Collaborative Japanese phonetic preedit did not arrive")
                assert phonetic["source"] == SOURCE and [phonetic["anchor"], phonetic["caret"]] == [4, 8]
                key("space")
                active_preedit = candidate
            else:
                key("ctrl+shift+u")
                code = "20ac" if scenario == "cancel" else "1f41d"
                subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", code], check=True)
                active_preedit = "u" + code
            pending = first.wait(lambda state: state["events"] and state["events"][-1]["preedit"] == active_preedit, "Real IBus preedit did not reach collaborative native control")
            assert pending["source"] == SOURCE and [pending["anchor"], pending["caret"]] == [4, 8]
            if not args.anthy:
                assert any(event.get("serverEvent", event.get("spontaneous", False)) for event in pending["keys"]), "No server key reached collaborative native control"
            if disconnected:
                second.command("offline")
                second.wait(lambda state: state["roomState"] == 2, "Peer did not become offline")
            remote = "Peer " + SOURCE[:-2] + "!\r\n"
            second.command("peer-edit")
            second.wait(lambda state: state["source"] == remote, "Peer did not author its independent insertion")
            if not disconnected:
                until(lambda: document.read_bytes() == remote.encode(), host, "Workspace never accepted peer insertion during composition")
            # Poll a fresh observation after the online host has accepted the edit.
            # This proves a queued update does not end or overwrite local preedit.
            for _ in range(3):
                retained = first.command()
                assert retained["source"] == SOURCE and [retained["anchor"], retained["caret"]] == [4, 8]
                assert retained["control"] == pending["control"] and retained["focused"]
                assert retained["events"][-1]["preedit"] == active_preedit and retained["nativeText"] == pending["nativeText"], "Peer activity ended or replaced native preedit"
                peer = second.command()
                assert peer["source"] == remote and presence(peer, None if disconnected else [9, 13]), "Private preedit leaked to peer source/presence"
            key("Escape" if scenario == "cancel" else "Return")
            if args.anthy and scenario == "cancel": key("Escape")
            local = SOURCE if scenario == "cancel" else SOURCE[:4] + candidate + SOURCE[8:]
            if disconnected:
                first.wait(lambda state: state["source"] == local, "Offline peer altered local composition outcome")
                assert second.command()["source"] == remote, "Disconnected peer received a hidden local update"
                second.command("online")
            merged = "Peer " + local[:-2] + "!\r\n"
            first_state = first.wait(lambda state: state["source"] == merged and state["roomState"] == 1, "First IME actor did not converge")
            second_state = second.wait(lambda state: state["source"] == merged and state["roomState"] == 1, "Second IME actor did not converge")
            selected = [9, 13] if scenario == "cancel" else [11, 11]
            assert [first_state["anchor"], first_state["caret"]] == selected
            second.wait(lambda state: presence(state, selected), "Final IME source selection did not reach peer")
            first.wait(lambda state: presence(state, [units(merged) - 2] * 2), "Peer caret did not rebase through composition")
            key("ctrl+z")
            first.wait(lambda state: state["source"] == remote, "Local IME Undo removed or changed the peer insertion")
            second.wait(lambda state: state["source"] == remote, "Peer did not receive local IME Undo")
            if scenario == "commit":
                first.wait(lambda state: [state["anchor"], state["caret"]] == [9, 13], "Local IME Undo did not restore rebased selected source")
                key("ctrl+shift+z")
                first.wait(lambda state: state["source"] == merged, "Local IME Redo did not restore candidate")
                second.wait(lambda state: state["source"] == merged, "Peer did not receive IME Redo")
            until(lambda: document.read_bytes() == merged.encode(), host, "Workspace persistence did not match converged IME source")
            peer_history = None
            if args.frontend == "gtk":
                subprocess.run(["xdotool", "windowfocus", "--sync", str(second.info["window"])], check=True)
                second.wait(lambda state: state["focused"], "Peer actor did not receive native focus")
                without_suffix = "Peer " + local
                key("ctrl+z")
                second.wait(lambda state: state["source"] == without_suffix, "Peer Undo changed the local composition or prefix")
                first.wait(lambda state: state["source"] == without_suffix, "First actor did not receive peer Undo")
                until(lambda: document.read_bytes() == without_suffix.encode(), host, "Workspace did not persist peer Undo")
                key("ctrl+shift+z")
                second.wait(lambda state: state["source"] == merged, "Peer Redo failed to restore only its suffix")
                first.wait(lambda state: state["source"] == merged, "First actor did not receive peer Redo")
                until(lambda: document.read_bytes() == merged.encode(), host, "Workspace did not persist peer Redo")
                peer_history = {"undoSource": without_suffix, "redoSource": merged,
                    "nativeShortcuts": True, "persisted": True}
            raw_keys = (args.output / "xinput.log").read_text().count("RawKeyPress") - raw_before if args.anthy else 0
            if args.anthy: assert raw_keys > 0, "Japanese room replay saw no raw server key event"
            result = {"profile": profile, "scenario": scenario, "disconnected": disconnected,
                "pids": [client.process.pid for client in clients], "endpoint": endpoint, "context": context,
                "source": merged, "sourceSelection": selected, "localUndoPreservedPeer": True, "peerHistory": peer_history, "rawKeyPresses": raw_keys}
            (directory / "result.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            for client in clients:
                client.command("quit")
                assert client.process.wait(timeout=5) == 0
            return result
        finally:
            for client in clients:
                client.close()
            stop(host)


def run(args, bus, until, stop):
    records = [replay_room(args, bus, until, stop, profile, scenario, disconnected)
        for profile in ["rust", "rust-prose", "rust-code"]
        for scenario in ["cancel", "commit"] for disconnected in [False, True]]
    (args.output / "ime-rooms.json").write_text(json.dumps(records, ensure_ascii=False, indent=2) + "\n")
    print("Real IBus native composition retained private source through peer edits, local history and room reconnect in 12 cases.", flush=True)

