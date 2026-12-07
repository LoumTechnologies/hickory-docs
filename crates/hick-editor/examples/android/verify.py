"""Drive the installed Compose fixture through Android's input dispatcher."""
import argparse
import asyncio
import json
import re
import os
from pathlib import Path
import subprocess
import sys
import time

PACKAGE = "org.hickorydocs.editor"
ACTIVITY = PACKAGE + "/org.hickorydocs.editor.fixture.FixtureActivity"


async def replay_live_pair(args, adb, shell, read):
    # Reuse the established workspace host and real TCP fault proxy; no fake Yrs server.
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "gtk"))
    from verify_room import RoomProxy, host_port, wait_for_room, stop

    workspace = args.output / "workspace"
    workspace.mkdir()
    seed = "one 😀\r\nsecond line\r\n"
    document = workspace / "room.md"
    document.write_bytes(seed.encode())
    env = {**os.environ, "HICKORY_STATE_DIR": str((args.output / "state").resolve())}
    log = (args.output / "host.log").open("wb")
    host = await asyncio.create_subprocess_exec(str(args.room_host.resolve()), "--workspace-host", str(workspace.resolve()), "0",
        env=env, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=log, start_new_session=True)
    serial = 0
    records = []

    async def snapshot(label, *extras):
        nonlocal serial
        serial += 1
        token = f"pair-{serial}-{label}"
        await asyncio.to_thread(shell, "am", "start", "-W", "-n", ACTIVITY, "--es", "record", token, *extras)
        state = await asyncio.to_thread(read, token)
        assert "error" not in state, state
        for index in range(2):
            image = await asyncio.to_thread(adb, "exec-out", "run-as", PACKAGE, "cat", f"files/{token}-{index}.png")
            assert image.stdout.startswith(b"\x89PNG\r\n\x1a\n")
            (args.output / f"{token}-{index}.png").write_bytes(image.stdout)
        (args.output / f"{token}.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
        records.append(dict(label=label, token=token))
        return state

    async def wait(label, predicate, seconds=35):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            state = await snapshot(label)
            if predicate(state): return state
            await asyncio.sleep(0.2)
        raise AssertionError(f"Android live pair did not reach {label}: {state}")

    def sources(state, expected):
        return all(a["source"] == expected for a in state["actors"])

    async def action(label, actor, command, *extras):
        state = await snapshot(label, "--ei", "actor", str(actor), "--es", "pairAction", command, *extras)
        assert state["actionAccepted"], state
        return state

    try:
        port = await asyncio.wait_for(host_port(host), 20)
        entry = await asyncio.wait_for(wait_for_room(port), 20)
        route = f"/api/ws?doc=doc:{entry}"
        first, second = RoomProxy(port), RoomProxy(port)
        first_server = await asyncio.start_server(first.connect, "127.0.0.1", 0)
        second_server = await asyncio.start_server(second.connect, "127.0.0.1", 0)
        async with first_server, second_server:
            try:
                endpoints = [f"ws://10.0.2.2:{server.sockets[0].getsockname()[1]}{route}" for server in (first_server, second_server)]
                await asyncio.to_thread(shell, "am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "live-pair",
                                        "--es", "firstEndpoint", endpoints[0], "--es", "secondEndpoint", endpoints[1])
                await asyncio.to_thread(read, "ready")
                joined = await wait("joined", lambda s: sources(s, seed) and all(a["roomState"] == "SYNCED" for a in s["actors"]))
                identities = [a["view"] for a in joined["actors"]]
                assert len(set(identities)) == 2 and all(a["attached"] and a["width"] > 500 for a in joined["actors"])
                await action("caret", 1, "select", "--el", "from", "6", "--el", "to", "6")
                await wait("peer-caret", lambda s: 6 in s["actors"][0]["peers"].values())
                second.interrupt(args.room_fault)
                await wait("offline", lambda s: s["actors"][1]["roomState"] in ("OFFLINE", "CONNECTING"), 40)
                await action("offline-edit", 1, "insert", "--el", "from", "0", "--es", "pairText", "O")
                await action("online-edit", 0, "insert", "--ez", "tail", "true", "--es", "pairText", "N")
                await wait("partitioned", lambda s: [a["source"] for a in s["actors"]] == [seed + "N", "O" + seed])
                await asyncio.wait_for(second.refused.wait(), 6)
                second.blocked = False
                merged = "O" + seed + "N"
                await wait("reconnected", lambda s: sources(s, merged) and all(a["roomState"] == "SYNCED" for a in s["actors"]))
                await wait("peer-caret-restored", lambda s: 1 in s["actors"][0]["peers"].values())
                await action("second-undo", 1, "undo")
                await wait("second-undone", lambda s: sources(s, seed + "N"))
                await action("second-redo", 1, "redo")
                await wait("second-redone", lambda s: sources(s, merged))
                await action("first-undo", 0, "undo")
                await wait("first-undone", lambda s: sources(s, "O" + seed))
                await action("first-redo", 0, "redo")
                final = await wait("converged", lambda s: sources(s, merged))
                assert [a["view"] for a in final["actors"]] == identities and all(a["attached"] for a in final["actors"])
                deadline = time.monotonic() + 12
                while document.read_bytes() != merged.encode() and time.monotonic() < deadline: await asyncio.sleep(0.1)
                assert document.read_bytes() == merged.encode(), "Android room source did not persist exact Unicode and CRLF"
                (args.output / "live-room.json").write_text(json.dumps(dict(fault=args.room_fault, records=records, final=final,
                    persisted=merged, endpoints=endpoints), ensure_ascii=False, indent=2) + "\n")
                print(f"Verified two Android room views, peer caret, offline edits, local Undo/Redo and exact persistence after {args.room_fault}.")
            finally:
                # Server.wait_closed waits for active transports, so stop clients
                # before exiting the server contexts, including failed scenarios.
                try:
                    await asyncio.to_thread(shell, "am", "force-stop", PACKAGE)
                finally:
                    for proxy in (first, second):
                        for writer in list(proxy.clients): writer.transport.abort()
    finally:
        await stop(host)
        log.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adb", type=Path)
    parser.add_argument("serial")
    parser.add_argument("apk", type=Path)
    parser.add_argument("readme", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--expect-page-size", type=int, choices=(4096, 16384))
    parser.add_argument("--room-host", type=Path)
    parser.add_argument("--room-fault", choices=("disconnect", "silent"), default="disconnect")
    focus = parser.add_mutually_exclusive_group()
    focus.add_argument("--service-ime-only", action="store_true")
    focus.add_argument("--rich-only", action="store_true")
    focus.add_argument("--benchmark-only", action="store_true")
    focus.add_argument("--accessibility-only", action="store_true")
    focus.add_argument("--native-parity-only", action="store_true")
    focus.add_argument("--live-room-only", action="store_true")
    focus.add_argument("--long-line-only", action="store_true")
    focus.add_argument("--selection-only", action="store_true")
    focus.add_argument("--large-paste-only", action="store_true")
    focus.add_argument("--arrows-only", action="store_true")
    focus.add_argument("--host-only", action="store_true")
    focus.add_argument("--secondary-selection-only", action="store_true")
    focus.add_argument("--grouped-input-only", action="store_true")
    focus.add_argument("--replicas-only", action="store_true")
    focus.add_argument("--wrapped-replicas-only", action="store_true")
    focus.add_argument("--wrap-only", action="store_true")
    focus.add_argument("--wrapped-touch-only", action="store_true")
    focus.add_argument("--wrap-font-only", action="store_true")
    focus.add_argument("--wrap-complete-only", action="store_true")
    focus.add_argument("--wrap-context-only", action="store_true")
    focus.add_argument("--wrap-anchor-only", action="store_true")
    focus.add_argument("--wrap-bidi-only", action="store_true")
    args = parser.parse_args()
    if args.live_room_only and args.room_host is None:
        parser.error("--live-room-only needs --room-host for an isolated workspace")
    args.output.mkdir()

    def adb(*command, data=None, check=True):
        return subprocess.run(
            [args.adb, "-s", args.serial, *command], input=data, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, check=check, timeout=45
        )

    def shell(*command):
        return adb("shell", *command).stdout

    def read(name):
        for _ in range(40):
            reply = adb("exec-out", "run-as", PACKAGE, "cat", f"files/{name}.json", check=False)
            if reply.returncode == 0 and reply.stdout.startswith(b"{"):
                return json.loads(reply.stdout)
            time.sleep(0.15)
        raise RuntimeError(f"Android fixture did not write {name}.json")

    def activate(profile):
        shell("am", "force-stop", PACKAGE)
        shell("run-as", PACKAGE, "rm", "-f", "files/ready.json")
        shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", profile)
        return read("ready")

    def record(name, *extras, accept=None, composed_pixels=False):
        # A shell input command may return before the input connection commits.
        # Sample only. Never repeat the edit while waiting for the expected state.
        for attempt in range(12):
            token = name if attempt == 0 else f"{name}-poll-{attempt}"
            capture = ("--ez", "composedPixels", "true") if composed_pixels else ()
            shell("am", "start", "-W", "-n", ACTIVITY, "--es", "record", token, *capture, *extras)
            state = read(token)
            if "captureError" in state:
                raise RuntimeError(f"Unable to capture Android editor window for {name}: {state['captureError']}")
            if (not composed_pixels or state.get("caretHit") is not None) and (accept is None or accept(state)):
                image = adb("exec-out", "run-as", PACKAGE, "cat", f"files/{token}.png").stdout
                assert image.startswith(b"\x89PNG\r\n\x1a\n"), f"Missing editor image for {name}"
                (args.output / f"{name}.png").write_bytes(image)
                if args.native_parity_only or args.accessibility_only or args.rich_only or args.service_ime_only:
                    (args.output / f"{name}.json").write_text(json.dumps(state, ensure_ascii=False, indent=2) + "\n")
                return state
            extras = ()
        details = {field: value for field, value in state.items() if field not in ("source", "clipboard", "wrappedText")}
        raise AssertionError(f"Android fixture did not reach {name}: {details}")

    def key(*event):
        shell("input", *event)

    def verify_wrapped_touch(evidence):
        original = activate("wrap-prose")["source"]
        projected = record("rust-touch-projection", accept=lambda state: state["nativeRows"] > 2)
        display = projected["wrappedText"]
        second = projected["secondRowStart"]
        # The authored break is the last newline. The two controls should
        # shape the same projection, with native offsets on the stock side.
        assert display.replace("\n", "") == original.replace("\r\n", "")
        end = display.index("\n", second)
        word_at = second
        while word_at < end and display[word_at].isspace():
            word_at += 1
        word_end = word_at
        while word_end < end and display[word_end].isalpha():
            word_end += 1
        assert word_end > word_at + 1
        target = word_at + (word_end - word_at) // 2

        def authored(offset):
            return offset - display.count("\n", 0, offset)

        aimed = record("rust-touch-coordinate", "--el", "reveal", str(authored(target)),
                       accept=lambda state: state["sourceSelection"] == [authored(target)] * 2)
        assert aimed["caretHit"][1] > projected["caretHit"][1]
        x, y = map(str, aimed["caretHit"])
        adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/native-wrap-touch.txt'", data=display.encode())
        for profile, label in (("native-wrap-touch", "native"), ("wrap-prose", "rust")):
            assert activate(profile)["source"] == (display if label == "native" else original)
            native = label == "native"
            selection_key = "selection" if native else "sourceSelection"
            selection_at = (lambda offset: offset) if native else authored
            key("tap", x, y)
            tap = record(f"{label}-wrapped-tap",
                         accept=lambda state: state[selection_key] == [selection_at(target)] * 2)
            key("swipe", x, y, x, y, "800")
            selected = [selection_at(word_at), selection_at(word_end)]
            press = record(f"{label}-wrapped-long-press",
                           accept=lambda state: state[selection_key] == selected)
            assert tap["source"] == press["source"] == (display if native else original)
            assert tap["caretHit"] == aimed["caretHit"]
            evidence[label] = {"tap": tap[selection_key], "longPress": press[selection_key],
                               "caretHit": tap["caretHit"]}
        for gesture in ("tap", "long-press"):
            reference = (args.output / f"native-wrapped-{gesture}.png").read_bytes()
            actual = (args.output / f"rust-wrapped-{gesture}.png").read_bytes()
            assert reference == actual, f"Android continuation differed after {gesture}"
        print("Matched Android taps, native word selection and viewport pixels on a wrapped continuation.")

    def verify_wrap_font(evidence):
        original = activate("wrap-prose")["source"]
        first = record("font-before", "--el", "reveal", "36", accept=lambda state: state["nativeRows"] > 2)
        assert first["sourceSelection"] == [36, 36]
        grown = record("font-grown", "--ef", "wrapFontPx", str(first["fontPx"] * 1.6),
                       accept=lambda state: state["nativeRows"] > first["nativeRows"]
                       and state["wrappedText"] != first["wrappedText"])
        restored = record("font-restored", "--ef", "wrapFontPx", str(first["fontPx"]),
                          accept=lambda state: state["wrappedText"] == first["wrappedText"]
                          and state["nativeRows"] == first["nativeRows"])
        for state in (grown, restored):
            assert state["contentWidth"] == first["contentWidth"] and state["source"] == original
            assert state["sourceSelection"] == first["sourceSelection"]
        assert (args.output / "font-before.png").read_bytes() == (args.output / "font-restored.png").read_bytes()
        evidence["fontReflow"] = {name: {key: state[key] for key in ("contentWidth", "fontPx", "nativeRows")}
                                  for name, state in (("before", first), ("grown", grown), ("restored", restored))}
        print("Verified Android font reflow at the same width with exact source and caret.")

    def verify_wrap_bidi(evidence):
        rtl = "مرحبا بالعالم אבגדה note123 🐝 example " * 6
        ltr = "Hello אבגדה مرحبا بالعالم notes 🐝 example " * 5
        original = rtl + "\r\n" + ltr + "\r\nFollowing row."
        assert activate("wrap-bidi")["source"] == original
        wrapped = record("bidi-wrap", accept=lambda state: state["nativeRows"] > 5 and state["windowFocused"])
        assert wrapped["wrappedText"].endswith("Following row.")
        direction_changes = sum(a != b for a, b in zip(wrapped["directions"], wrapped["directions"][1:]))
        assert wrapped["directions"][0] == -1 and wrapped["directions"][-1] == 1 and direction_changes == 1
        assert wrapped["wrappedText"].replace("\n", "").replace("\u200e", "").replace("\u200f", "") == original.replace("\r\n", "")
        first = wrapped["wrappedText"].split("\n", 1)[0]
        seam = len(first.encode("utf-16-le")) // 2
        record("bidi-seam", "--el", "reveal", str(seam),
               accept=lambda state: state["sourceSelection"] == [seam] * 2 and state["selection"] == [seam + 2] * 2)
        key("keyevent", "KEYCODE_DPAD_RIGHT")
        record("bidi-seam-right", accept=lambda state: state["selection"] == [seam] * 2
               and state["sourceSelection"] == [seam] * 2)
        key("keyevent", "KEYCODE_DPAD_LEFT")
        record("bidi-seam-left", accept=lambda state: state["selection"] == [seam + 2] * 2
               and state["sourceSelection"] == [seam] * 2)
        at = len(rtl[:rtl.index("مرحبا", 80) + 2].encode("utf-16-le")) // 2
        shown = record("bidi-reveal", "--el", "reveal", str(at),
                       accept=lambda state: state["sourceSelection"] == [at, at])
        key("tap", *map(str, shown["caretHit"]))
        record("bidi-tap", accept=lambda state: state["sourceSelection"] == [at, at])
        expected = original.encode("utf-16-le")
        expected = (expected[:at * 2] + "!".encode("utf-16-le") + expected[at * 2:]).decode("utf-16-le")
        record("bidi-insert", "--es", "wrapCommit", "!",
               accept=lambda state: state["source"] == expected and state["sourceSelection"] == [at + 1] * 2)
        undo = record("bidi-undo", "--es", "history", "undo",
                      accept=lambda state: state["source"] == original and state["sourceSelection"] == [at] * 2)
        assert undo["wrappedText"] == wrapped["wrappedText"]
        record("bidi-all", "--es", "clipboardAction", "all")
        record("bidi-copy", "--es", "clipboardAction", "copy",
               accept=lambda state: state["clipboard"] == original)
        evidence["bidi"] = {"directions": wrapped["directions"], "caret": shown["sourceSelection"]}
        print("Verified Android bidi wrapping, seam arrows, tap, input, Undo and exact CRLF copy.")

    def verify_wrap_anchor(evidence):
        original = activate("wrap-complete")["source"]
        record("anchor-ready", accept=lambda state: state["nativeRows"] > 200)
        first = record("anchor-before", "--ei", "wrapScrollRow", "180")
        assert first["readingOffset"] > 1_000 and first["readingInset"] == 3
        grown = record("anchor-grown", "--ef", "wrapFontPx", str(first["fontPx"] * 1.2),
                       accept=lambda state: state["nativeRows"] > first["nativeRows"])
        assert grown["contentWidth"] == first["contentWidth"]
        narrowed = record("anchor-narrowed", "--ef", "wrapWidthFraction", "0.75",
                          accept=lambda state: state["nativeRows"] > grown["nativeRows"])
        assert narrowed["contentWidth"] < grown["contentWidth"] and narrowed["fontPx"] == grown["fontPx"]
        for before, after in ((first, grown), (grown, narrowed)):
            assert after["source"] == original and after["sourceSelection"] == first["sourceSelection"]
            # The old top offset may become an interior offset of the new first row.
            drift = before["readingOffset"] - after["readingOffset"]
            assert 0 <= drift < after["readingRowUnits"], (before["readingOffset"], after["readingOffset"])
            assert after["readingInset"] == before["readingInset"]
        evidence["readingPosition"] = {
            label: {key: state[key] for key in ("readingOffset", "readingRowUnits", "readingInset", "fontPx", "contentWidth")}
            for label, state in (("before", first), ("grown", grown), ("narrowed", narrowed))
        }
        print("Verified Android font and width reflow keep the reading position inside the first visible wrapped row.")

    def verify_oversized_row_pages(evidence, middle):
        native = activate("native-long-line")["source"].encode("utf-16-le")

        def source_offset(display):
            complete_newlines = native[:display * 2].decode("utf-16-le").count("\n")
            return display + complete_newlines

        # Start both controls deep in the wide row. The measured native
        # offsets define where the caret should move among short rows.
        moves = ((True, "DOWN"), (True, "UP"), (False, "DOWN"), (False, "UP"))
        traces = {}
        for profile in ("native-long-line", "long-line"):
            native_control = profile == "native-long-line"
            if not native_control:
                activate(profile)
            selection = "selection" if native_control else "sourceSelection"
            record(f"{profile}-page-middle", "--el", "reveal", str(middle),
                   accept=lambda state: state[selection] == [middle, middle])
            results = []
            for index, (shift, direction) in enumerate(moves):
                button = f"KEYCODE_PAGE_{direction}"
                if shift:
                    key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", button)
                else:
                    key("keyevent", button)
                expected = None if native_control else traces["native-long-line"][index]
                state = record(f"{profile}-page-wide-{index}",
                               accept=None if expected is None else lambda state: state[selection] == expected)
                if native_control:
                    results.append(list(map(source_offset, state[selection])))
                else:
                    assert state["windowUnits"] <= 32768
                    if direction == "DOWN":
                        assert state["windowPrefix"].startswith(("First short row", "Following row"))
                        assert state["sourcePosition"][0] > 0
                    results.append(state[selection])
            traces[profile] = results
        assert traces["native-long-line"] == traces["long-line"], traces
        evidence["pagesAcrossWideRow"] = traces
        print("Matched native page and Shift-page selection from a 95,000-unit line.")

    def verify_long_line(evidence):
        # A giant row may consume the native span. Its middle, true end,
        # and later source rows still need valid navigation and exact edits.
        long_row = ("Android long head:" + "x" * 40_000 + "😀middle" + "y" * 55_000 + "Android long tail")
        length = len(long_row.encode("utf-16-le")) // 2
        middle = len("Android long head:") + 40_000
        verify_oversized_row_pages(evidence, middle)
        opened = activate("long-line")
        assert opened["windowUnits"] <= 32768 and opened["windowPrefix"].startswith("Android long head:")
        middle_state = record("long-middle", "--el", "reveal", str(middle),
                              accept=lambda state: state["sourceSelection"] == [middle, middle])
        assert middle_state["windowUnits"] <= 32768 and middle_state["source"] == long_row + "\r\n"
        assert middle_state["sourcePosition"] == [0, middle]
        pair = record("long-split-pair", "--el", "reveal", str(middle + 1))
        assert pair["sourceSelection"] == [middle, middle], pair["sourceSelection"]
        split_crlf = record("long-split-crlf", "--el", "reveal", str(length + 1))
        assert split_crlf["sourceSelection"] == [middle, middle], split_crlf["sourceSelection"]
        key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_MOVE_END")
        record("long-select-end", accept=lambda state: state["sourceSelection"] == [middle, length])
        key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_MOVE_HOME")
        record("long-select-home", accept=lambda state: state["sourceSelection"] == [middle, 0])
        key("keyevent", "KEYCODE_MOVE_END")
        end = record("long-end", accept=lambda state: state["sourceSelection"] == [length, length])
        assert end["sourcePosition"] == [0, length]
        key("keyevent", "KEYCODE_Z")
        record("long-type", accept=lambda state: state["source"] == long_row + "z\r\n")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        record("long-undo", accept=lambda state: state["source"] == long_row + "\r\n")
        key("keyevent", "KEYCODE_MOVE_HOME")
        record("long-home", accept=lambda state: state["sourceSelection"] == [0, 0])
        key("keyevent", "KEYCODE_ENTER")
        record("long-crlf", accept=lambda state: state["source"] == "\r\n")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        record("long-home-again", accept=lambda state: state["source"] == long_row + "\r\n"
               and state["sourceSelection"] == [0, 0])
        after = record("long-scroll-past", "--el", "top", "1",
                       accept=lambda state: state["windowPrefix"].startswith("First short row\n"))
        assert after["windowUnits"] <= 32768
        key("keyevent", "KEYCODE_X")
        record("long-return-to-caret", accept=lambda state: state["source"] == "x" + long_row + "\r\n")
        next_row = length + 3  # The inserted x and the source CRLF.
        next_state = record("long-next-row-position", "--el", "reveal", str(next_row),
                            accept=lambda state: state["sourceSelection"] == [next_row, next_row])
        assert next_state["sourcePosition"] == [1, 0]
        evidence["longLine"] = {"sourceUnits": length, "nativeWindowCap": 32768}
        print("Verified Compose source jumps, native line edges, CRLF and edits on a 95,000-unit row.")

    def verify_document_boundaries(evidence):
        # EditText consumes Control+Home/End. With Shift, its ordered
        # selection endpoints retain the original anchor through reversal.
        native = activate("native-selection")
        units = len(native["source"].encode("utf-16-le")) // 2
        anchor = native["selection"][0]
        steps = ((True, "END", [anchor, units]), (True, "HOME", [anchor, 0]),
                 (False, "END", [units, units]), (False, "HOME", [0, 0]))
        traces, positions = {}, {}
        for profile in ("native-selection", "selection"):
            if profile == "selection":
                initial = activate(profile)
                assert initial["source"] == native["source"] and units > initial["windowUnits"]
            selection = "selection" if profile == "native-selection" else "sourceSelection"
            states, caret_hits = [], []
            for shift, edge, expected in steps:
                modifiers = ("KEYCODE_CTRL_LEFT", "KEYCODE_SHIFT_LEFT") if shift else ("KEYCODE_CTRL_LEFT",)
                key("keycombination", "-t", "80", *modifiers, f"KEYCODE_MOVE_{edge}")
                state = record(f"{profile}-edge-{edge.lower()}-{int(shift)}", composed_pixels=True,
                               accept=lambda current: current[selection] == expected)
                assert state["source"] == native["source"]
                if profile == "selection":
                    assert state["windowUnits"] <= 32768
                states.append(state[selection])
                caret_hits.append(state["caretHit"])
            traces[profile] = states
            positions[profile] = caret_hits
        assert traces["native-selection"] == traces["selection"]
        assert positions["native-selection"] == positions["selection"], positions
        matching_images = []
        for shift, edge, _ in steps:
            tail = f"edge-{edge.lower()}-{int(shift)}.png"
            native_image = (args.output / f"native-selection-{tail}").read_bytes()
            rust_image = (args.output / f"selection-{tail}").read_bytes()
            assert native_image == rust_image, f"Rendered Android editor differs at {tail}"
            matching_images.append(tail)
        evidence["documentBoundaries"] = {
            "selections": traces, "caretCoordinates": positions, "byteIdenticalImages": matching_images,
        }
        print(f"Matched native Control+Home/End and Shift selection across {units} UTF-16 units "
              f"with {len(matching_images)} byte-identical editor images.")

    def verify_line_boundaries(evidence):
        native = activate("native-selection-lf")["source"]
        source = native.replace("\n", "\r\n")
        source_bytes = source.encode("utf-16-le")
        crlf = "\r\n".encode("utf-16-le")
        lf = "\n".encode("utf-16-le")
        end = len(source_bytes) // 2
        first_line_end = source_bytes.index(crlf) // 2

        def visible_offset(offset):
            prefix = source_bytes[:offset * 2]
            return len(prefix.replace(crlf, lf)) // 2

        steps = [
            (("CTRL_LEFT", "MOVE_END"), [end, end]),
            (("CTRL_LEFT", "SHIFT_LEFT", "MOVE_HOME"), [end, 0]),
            (("SHIFT_LEFT", "MOVE_END"), [end, first_line_end]),
            (("SHIFT_LEFT", "MOVE_HOME"), [end, 0]),
            (("MOVE_END",), [first_line_end, first_line_end]),
        ]
        traces = {}
        for profile in ("native-selection-lf", "selection"):
            windows = profile == "selection"
            if windows:
                assert activate(profile)["source"] == source
            selection = "sourceSelection" if windows else "selection"
            states = []
            for index, (keys, expected) in enumerate(steps):
                event = ("keyevent",) if len(keys) == 1 else ("keycombination", "-t", "80")
                key(*event, *(f"KEYCODE_{name}" for name in keys))
                # Compare the native control with exactly the same display
                # lines. Separately require the Rust source to keep its CRLF.
                visible = list(map(visible_offset, expected))
                state = record(f"{profile}-line-edge-{index}", composed_pixels=True,
                               accept=lambda current: current[selection] == (expected if windows else visible))
                assert state["source"] == (source if windows else native)
                states.append({"selection": visible, "caret": state["caretHit"]})
            traces[profile] = states
        assert traces["native-selection-lf"] == traces["selection"], traces
        for index in range(len(steps)):
            native_image = args.output / f"native-selection-lf-line-edge-{index}.png"
            rust_image = args.output / f"selection-line-edge-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android line edge differs at step {index}"
        evidence["lineBoundaries"] = traces
        print("Matched native line-edge selection and rendered pixels across virtual windows.")

    def verify_arrows(evidence):
        native = activate("native-selection-lf")["source"]
        source = native.replace("\n", "\r\n")
        raw = source.encode("utf-16-le")
        crlf, lf = "\r\n".encode("utf-16-le"), "\n".encode("utf-16-le")

        def display(offset):
            return len(raw[:offset * 2].replace(crlf, lf)) // 2

        steps = [
            ("CTRL_LEFT", "MOVE_END"), ("CTRL_LEFT", "SHIFT_LEFT", "MOVE_HOME"),
            ("SHIFT_LEFT", "DPAD_DOWN"), ("SHIFT_LEFT", "DPAD_DOWN"), ("SHIFT_LEFT", "DPAD_UP"),
            ("DPAD_UP",), ("CTRL_LEFT", "SHIFT_LEFT", "MOVE_END"),
            ("SHIFT_LEFT", "DPAD_UP"), ("SHIFT_LEFT", "DPAD_UP"), ("SHIFT_LEFT", "DPAD_DOWN"),
            ("DPAD_DOWN",),
        ]
        traces = {}
        for mode in ("native-selection-lf", "selection"):
            windowed = mode == "selection"
            if windowed:
                assert activate(mode)["source"] == source
            states = []
            for index, keys in enumerate(steps):
                event = ("keyevent",) if len(keys) == 1 else ("keycombination", "-t", "80")
                key(*event, *(f"KEYCODE_{name}" for name in keys))
                expected = traces["native-selection-lf"][index] if windowed else None
                state = record(f"{mode}-arrow-{index}", composed_pixels=True, accept=None if expected is None
                               else lambda current: list(map(display, current["sourceSelection"])) == expected)
                assert state["source"] == (source if windowed else native)
                states.append(list(map(display, state["sourceSelection"])) if windowed else state["selection"])
            traces[mode] = states
        assert traces["native-selection-lf"] == traces["selection"], traces
        assert traces["selection"][2][1] > traces["selection"][1][1], traces
        assert traces["selection"][7][1] < traces["selection"][6][1], traces
        for index in range(len(steps)):
            native_image = args.output / f"native-selection-lf-arrow-{index}.png"
            rust_image = args.output / f"selection-arrow-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android arrow movement differs at step {index}"
        evidence["verticalArrows"] = traces
        print(f"Matched native Up/Down, Shift selection and directed collapse in {len(steps)} byte-identical editor images.")

    def verify_pages(evidence):
        movements = ((False, "down"), (True, "down"), (True, "down"), (True, "up"), (False, "up"), (False, "up"))
        native = activate("native-selection-lf")
        initial = native["selection"]
        source = native["source"].replace("\n", "\r\n")
        encoded = source.encode("utf-16-le")
        crlf = "\r\n".encode("utf-16-le")
        lf = "\n".encode("utf-16-le")

        def display(offset):
            return len(encoded[:offset * 2].replace(crlf, lf)) // 2

        traces = {}
        for mode in ("native-selection-lf", "selection"):
            windowed = mode == "selection"
            if windowed:
                assert activate(mode)["source"] == source
            states = []
            for index, (shift, direction) in enumerate(movements):
                button = f"KEYCODE_PAGE_{direction.upper()}"
                if shift:
                    key("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", button)
                else:
                    key("keyevent", button)
                expected = traces["native-selection-lf"][index]["selection"] if windowed else None
                state = record(f"{mode}-page-{index}", composed_pixels=True, accept=None if expected is None
                               else lambda value: list(map(display, value["sourceSelection"])) == expected)
                assert state["source"] == (source if windowed else native["source"])
                if windowed:
                    assert state["windowUnits"] <= 32768
                selection = list(map(display, state["sourceSelection"])) if windowed else state["selection"]
                states.append({"selection": selection, "caret": state["caretHit"]})
            traces[mode] = states
        assert initial == traces["selection"][-1]["selection"]
        assert traces["native-selection-lf"] == traces["selection"], traces
        for index, _ in enumerate(movements):
            native_image = args.output / f"native-selection-lf-page-{index}.png"
            rust_image = args.output / f"selection-page-{index}.png"
            assert native_image.read_bytes() == rust_image.read_bytes(), f"Rendered Android page movement differs at step {index}"
        evidence["pageMovement"] = traces
        print("Matched native Page Up/Down, Shift selection and rendered pixels across virtual windows.")

    def verify_document_selection(evidence):
        verify_document_boundaries(evidence)
        verify_line_boundaries(evidence)
        verify_pages(evidence)
        verify_arrows(evidence)
        original = activate("selection")["source"]
        units = len(original.encode("utf-16-le")) // 2
        entire = [0, units]
        scroll = record("selection-scroll", "--el", "top", "2000")
        assert scroll["sourceTopLine"] == 2000, scroll["sourceTopLine"]

        def shortcut(letter):
            key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", f"KEYCODE_{letter}")

        def restored(state):
            return state["source"] == original and state["sourceSelection"] == entire

        shortcut("A")
        selected = record("selection-all-key", accept=restored)
        assert selected["sourceTopLine"] == scroll["sourceTopLine"]
        assert 0 <= selected["selection"][0] < selected["selection"][1] <= selected["windowUnits"] <= 32768
        record("selection-all-menu", "--es", "clipboardAction", "all", accept=restored)
        record("selection-copy-menu", "--es", "clipboardAction", "copy",
               accept=lambda state: restored(state) and state["clipboard"] == original)

        key("keyevent", "KEYCODE_X")
        record("selection-type", accept=lambda state: state["source"] == "x" and
               state["sourceSelection"] == [1, 1])
        shortcut("Z")
        record("selection-type-undo", accept=restored)

        record("selection-paste", "--ez", "fixturePaste", "true", "--es", "clipboardAction", "paste",
               accept=lambda state: state["source"] == "replacement 🐾\r\nnext")
        shortcut("Z")
        record("selection-paste-undo", accept=restored)
        shortcut("X")
        record("selection-cut-key", accept=lambda state: state["source"] == "" and
               state["clipboard"] == original and state["sourceSelection"] == [0, 0])
        shortcut("Z")
        record("selection-cut-undo", accept=restored)

        key("keyevent", "KEYCODE_DEL")
        record("selection-delete", accept=lambda state: state["source"] == "")
        shortcut("Z")
        record("selection-delete-undo", accept=restored)
        readonly = record("selection-read-only", "--ez", "readOnly", "true",
                          "--ez", "fixturePaste", "true", "--es", "clipboardAction", "cut")
        assert readonly["source"] == original and readonly["clipboard"] == "replacement 🐾\nnext"
        readonly = record("selection-read-only-paste", "--es", "clipboardAction", "paste")
        assert readonly["source"] == original
        key("keyevent", "KEYCODE_DPAD_RIGHT")
        record("selection-collapse-right", accept=lambda state: state["sourceSelection"] == [units, units])
        shortcut("A")
        record("selection-before-left", accept=restored)
        key("keyevent", "KEYCODE_DPAD_LEFT")
        record("selection-collapse-left", accept=lambda state: state["sourceSelection"] == [0, 0])
        evidence["selection"] = {"sourceUnits": units, "nativeWindowUnits": selected["windowUnits"]}
        print(f"Verified document selection, clipboard, replacement and undo over {units} UTF-16 units.")

    def verify_host_commands(evidence):
        sample = "a😀\r\nsecond café\r\n"
        assert activate("host")["source"] == sample
        assert record("host-atomic-model-edits", "--es", "sourceCommand", "atomic-model-edits")["sourceCommandResult"]
        record("host-retain", "--es", "sourceCommand", "retain")

        def command(label, action, start, end):
            return record(label, "--es", "sourceCommand", action, "--el", "from", str(start), "--el", "to", str(end))

        selected = command("host-directed-selection", "select", 11, 5)
        assert selected["sourceCommandResult"] and selected["sourceSelection"] == [11, 5]
        for index in (2, 4):
            split = command(f"host-split-{index}", "replace", index, index)
            assert not split["sourceCommandResult"] and split["source"] == sample and not split["sourceChanges"]
        record("host-deny", "--ez", "denyEdits", "true")
        refused = command("host-denied-command", "replace", 5, 11)
        assert not refused["sourceCommandResult"] and refused["source"] == sample
        key("keyevent", "KEYCODE_X")
        refused_key = record("host-denied-key", accept=lambda state: state["selection"] == [10, 4])
        assert refused_key["source"] == sample and not refused_key["sourceChanges"]
        rollback = record("host-change-permission", "--es", "sourceCommand", "change-permission-during-rollback")
        assert rollback["source"] == sample and not rollback["sourceChanges"]
        applied = command("host-replace", "replace", 5, 11)
        expected = "a😀\r\nthird🐝 café\r\n"
        forward = [5, "second", "third🐝"]
        reverse = [5, "third🐝", "second"]
        assert applied["sourceCommandResult"] and applied["source"] == expected
        assert applied["sourceChanges"] == [forward] and applied["sourceSelection"] == [12, 12]
        refused = record("host-refuse-undo", "--ez", "denyEdits", "true", "--es", "history", "undo")
        assert refused["source"] == expected and refused["sourceChanges"] == [forward]
        undone = record("host-undo", "--ez", "denyEdits", "false", "--es", "history", "undo")
        assert undone["source"] == sample and undone["sourceSelection"] == [11, 5]
        assert undone["sourceChanges"] == [forward, reverse]
        for action in ("replace", "select"):
            stale = command(f"host-same-text-stale-{action}", action, 5, 11)
            assert not stale["sourceCommandResult"] and stale["source"] == sample
            assert stale["sourceSelection"] == [11, 5] and stale["sourceChanges"] == [forward, reverse]
        redone = record("host-redo", "--es", "history", "redo")
        assert redone["source"] == expected and redone["sourceChanges"] == [forward, reverse, forward]
        key("keyevent", "KEYCODE_Y")
        typed = record("host-typing", accept=lambda state: state["source"] == "a😀\r\nthird🐝y café\r\n")
        assert typed["sourceChanges"] == [forward, reverse, forward, [12, "", "y"]]
        evidence["hostChanges"] = typed["sourceChanges"]

        assert activate("host")["source"] == sample
        record("host-batch-retain", "--es", "sourceCommand", "retain")
        command("host-batch-selection", "select", 11, 5)
        blocked = record("host-batch-block-second", "--es", "sourceCommand", "batch", "--el", "denyOffset", "5")
        assert not blocked["sourceCommandResult"] and blocked["source"] == sample
        assert blocked["sourceSelection"] == [11, 5] and not blocked["sourceTransactions"]
        applied = record("host-batch-commit", "--es", "sourceCommand", "batch", "--el", "denyOffset", "-1")
        expected = "zero😀\r\n🐝 café\r\n"
        forward = [[0, "a", "zero"], [5, "second", "🐝"]]
        inverse = [[0, "zero", "a"], [8, "🐝", "second"]]
        assert applied["sourceCommandResult"] and applied["source"] == expected
        assert applied["sourceTransactions"] == [forward] and not applied["sourceChanges"]
        denied_undo = record("host-batch-block-undo", "--es", "history", "undo", "--el", "denyOffset", "8")
        assert denied_undo["source"] == expected and denied_undo["sourceTransactions"] == [forward]
        undone = record("host-batch-undo", "--es", "history", "undo", "--el", "denyOffset", "-1")
        assert undone["source"] == sample and undone["sourceSelection"] == [11, 5]
        assert undone["sourceTransactions"] == [forward, inverse]
        stale = record("host-batch-stale", "--es", "sourceCommand", "batch")
        assert not stale["sourceCommandResult"] and stale["source"] == sample
        redone = record("host-batch-redo", "--es", "history", "redo")
        assert redone["source"] == expected and redone["sourceTransactions"] == [forward, inverse, forward]
        evidence["hostTransactions"] = redone["sourceTransactions"]
        print("Verified guarded Android host commands, revision identity and atomic Undo and Redo.")

    page_size = int(shell("getconf", "PAGE_SIZE"))
    if args.expect_page_size is not None:
        assert page_size == args.expect_page_size, f"Android reports page size {page_size}"
    adb("install", "-r", str(args.apk))
    shell("pm", "clear", PACKAGE)
    evidence = {"pageSize": page_size}
    try:
        if args.service_ime_only:
            original = "one café 🐝\r\nsecond line\r\n"
            prior = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
            method = shell("settings", "get", "secure", "default_input_method").decode().strip()
            assert method == "com.android.inputmethod.latin/.LatinIME", method
            evidence["inputMethod"] = method
            evidence["showImeWithHardwareBefore"] = prior
            try:
                shell("settings", "put", "secure", "show_ime_with_hard_keyboard", "1")
                for profile in ("native-service-ime", "service-ime"):
                    native = profile.startswith("native")
                    expected_original = original.replace("\r\n", "\n") if native else original
                    initial = activate(profile)
                    assert initial["source"] == expected_original and initial["selection"] == [4, 8]
                    shown = record(profile + "-shown", "--ez", "showServiceIme", "true")
                    limit = time.monotonic() + 10
                    while True:
                        method_state = shell("dumpsys", "input_method").decode()
                        if "mIsInputViewShown=true" in method_state: break
                        assert time.monotonic() < limit, "LatinIME input view did not show"
                        time.sleep(.1)
                    assert "mLocale = en_US" in method_state and "shouldShowSuggestions" in method_state
                    (args.output / (profile + "-input-method.txt")).write_text(method_state)
                    windows = shell("dumpsys", "window", "windows").decode()
                    region = windows.split(" InputMethod}:", 1)[1].split("\n  Window #", 1)[0]
                    bounds = re.search(r"touchable region=SkRegion\(\((\d+),(\d+),(\d+),(\d+)\)\)", region)
                    assert bounds, region
                    left, top, right, bottom = map(int, bounds.groups())
                    width, height = right - left, bottom - top
                    assert width > 0 and height > 0
                    # Observed Android 16 AOSP en_US QWERTY geometry, relative to
                    # the actual IME touch region including its candidate strip.
                    locations = {"h": (.60, .46), "e": (.25, .25), "l": (.90, .46),
                                 "o": (.85, .25), "space": (.50, .88)}
                    states = []
                    for index, letter in enumerate("hello", 1):
                        x, y = locations[letter]
                        shell("input", "tap", str(round(left + width * x)), str(round(top + height * y)))
                        candidate = "hello"[:index]
                        pending = record(f"{profile}-preedit-{index}", accept=lambda state:
                            state["nativeText"] == original.replace("\r\n", "\n").replace("café", candidate)
                            and state["composingStart"] == 4 and state["composingEnd"] == 4 + index)
                        assert pending["control"] == shown["control"] and pending["windowFocused"]
                        if not native:
                            assert pending["source"] == original and pending["sourceSelection"] == [4, 8]
                        states.append(pending)
                        if index == 3:
                            for step, fraction in enumerate((.6, 1.0)):
                                resized = record(f"{profile}-preedit-resize-{step}", "--ef", "wrapWidthFraction", str(fraction),
                                    accept=lambda state: abs(state["width"] - shown["width"] * fraction) <= 1)
                                assert resized["nativeText"] == pending["nativeText"]
                                assert (resized["composingStart"], resized["composingEnd"]) == (4, 7)
                                assert resized["control"] == shown["control"]
                                if not native:
                                    assert resized["source"] == original and resized["sourceSelection"] == [4, 8]
                                states.append(resized)
                    (args.output / (profile + "-preedit-screen.png")).write_bytes(adb("exec-out", "screencap", "-p").stdout)
                    x, y = locations["space"]
                    shell("input", "tap", str(round(left + width * x)), str(round(top + height * y)))
                    expected = expected_original.replace("café", "hello ")
                    committed = record(profile + "-committed", accept=lambda state:
                        state["source"] == expected and state["composingStart"] == -1)
                    assert committed["control"] == shown["control"]
                    undos = 0
                    undone = committed
                    while undone["source"] != expected_original and undos < 3:
                        undos += 1
                        undone = record(f"{profile}-undo-{undos}", "--es", "history", "undo")
                        if not native and undos == 1:
                            correction = record(profile + "-correction-region", accept=lambda state:
                                state["composingStart"] == 4 and state["composingEnd"] == 9)
                            assert correction["source"] == original.replace("café", "hello")
                            assert correction["canUndo"] is True
                    assert undone["source"] == expected_original, undone
                    if not native: assert undone["sourceSelection"] == [4, 8]
                    for number in range(undos):
                        redone = record(f"{profile}-redo-{number}", "--es", "history", "redo")
                    assert redone["source"] == expected and redone["control"] == shown["control"]
                    evidence[profile] = {"bounds": [left, top, right, bottom], "undoCommands": undos,
                        "pending": states, "committed": committed, "redone": redone}
                    key("keyevent", "KEYCODE_BACK")
                for step in range(2):
                    reference = (args.output / f"native-service-ime-preedit-resize-{step}.png").read_bytes()
                    actual = (args.output / f"service-ime-preedit-resize-{step}.png").read_bytes()
                    assert actual == reference, "Resized real-IME viewport pixels differ from stock EditText"
                evidence["resizePixelPairs"] = 2
                activate("service-ime")
                readonly = record("service-ime-readonly-shown", "--ez", "showServiceIme", "true")
                limit = time.monotonic() + 10
                while "mIsInputViewShown=true" not in shell("dumpsys", "input_method").decode():
                    assert time.monotonic() < limit, "LatinIME did not reopen for the read-only guard"
                    time.sleep(.1)
                left, top, right, bottom = evidence["service-ime"]["bounds"]
                shell("input", "tap", str(round(left + (right - left) * .60)), str(round(top + (bottom - top) * .46)))
                record("service-ime-readonly-preedit", accept=lambda state:
                    state["nativeText"] == original.replace("\r\n", "\n").replace("café", "h")
                    and state["composingStart"] == 4)
                denied = record("service-ime-readonly-undo", "--ez", "readOnly", "true", "--es", "history", "undo")
                assert denied["source"] == original and denied["canUndo"] is False and denied["canRedo"] is False
                assert denied["control"] == readonly["control"]
                evidence["readOnlyHistory"] = denied
                key("keyevent", "KEYCODE_BACK")
            finally:
                if prior == "null": shell("settings", "delete", "secure", "show_ime_with_hard_keyboard")
                else: shell("settings", "put", "secure", "show_ime_with_hard_keyboard", prior)
                restored = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
                assert restored == prior
                evidence["showImeWithHardwareRestored"] = restored
                (args.output / "service-ime.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            print("Compared actual LatinIME touch composition, commit and history against stock Android EditText.")
            return
        if args.live_room_only:
            asyncio.run(replay_live_pair(args, adb, shell, read))
            return
        if args.rich_only:
            initial = activate("rich")
            original = initial["source"]
            identity = initial["richView"]
            assert initial["richPending"] and initial["richBlocks"] == 0
            record("rich-head", "--el", "reveal", "0")
            key("keyevent", "KEYCODE_X")
            typed = record("rich-input-while-pending", accept=lambda state: state["source"] == "x" + original)
            assert typed["richPending"] and typed["richBlocks"] == 0 and typed["richView"] == identity
            released = record("rich-current", "--es", "richAction", "release-index",
                              accept=lambda state: state["richCurrent"] and state["richStale"] > 0)
            assert released["richBlocks"] >= 3 and not released.get("richError")
            record("rich-undo-pending-input", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            selected = record("rich-code-selected", "--es", "richAction", "select-code")
            selected = record("rich-code-copied", "--es", "clipboardAction", "copy")
            assert selected["clipboard"] == "`code`"
            selected_source = selected["sourceSelection"]
            table = record("rich-table", "--es", "richAction", "open-table",
                           accept=lambda state: state["richOpen"] and state.get("richCellKinds", []).count("android.widget.EditText") == 1)
            (args.output / "table-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            refused = record("rich-refuse-syntax", "--es", "richAction", "commit-cell", "--ez", "invalidRichCell", "true")
            assert refused["richCommit"] is False and refused["source"] == original
            record("rich-focus-cell", "--es", "richAction", "focus-cell", accept=lambda state: state["richEntryFocused"])
            key("text", "value42")
            draft = record("rich-native-cell-draft", accept=lambda state: state.get("richDraft") == "value42")
            assert draft["source"] == original
            changed = original.replace("| 🐝 |", "| value42 |")
            committed = record("rich-cell-committed", "--es", "richAction", "commit-cell",
                               accept=lambda state: state["source"] == changed and state["richCurrent"])
            assert committed["richCommit"] and committed["sourceSelection"] == selected_source
            stale = record("rich-old-cell-refused", "--es", "richAction", "stale-cell")
            assert stale["richCommit"] is False and stale["source"] == changed
            record("rich-cell-undone", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            stale = record("rich-equal-bytes-stale-cell", "--es", "richAction", "stale-cell")
            assert stale["richCommit"] is False and stale["source"] == original
            inline = record("rich-inline-math", "--es", "richAction", "open-inline",
                            accept=lambda state: state.get("richTypeset") == "\\frac{a}{b}")
            assert inline["richRect"][2] > inline["richRect"][0] and inline["richRect"][3] > inline["richRect"][1]
            raw = original.encode("utf-16-le")
            a, b = inline["richInline"]
            assert "\\frac{a}{b}" in raw[a * 2:b * 2].decode("utf-16-le")
            (args.output / "inline-math-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            record("rich-reveal-inline", "--es", "richAction", "reveal-inline")
            key("keyevent", "KEYCODE_X")
            edited = original.replace("\\frac", "x\\frac", 1)
            record("rich-adjacent-input", accept=lambda state: state["source"] == edited and state["richCurrent"])
            record("rich-current-inline-math", "--es", "richAction", "open-inline",
                   accept=lambda state: state.get("richTypeset") == "x\\frac{a}{b}")
            record("rich-math-undone", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original and state["richCurrent"])
            display = record("rich-display-math", "--es", "richAction", "open-display",
                             accept=lambda state: state.get("richTypeset", "").strip() == "x^2+y^2")
            assert display["richView"] == identity
            (args.output / "display-math-screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
            record("rich-close-math", "--es", "richAction", "close-preview")
            readonly = record("rich-readonly-table", "--ez", "denyEdits", "true", "--es", "richAction", "open-table",
                              accept=lambda state: bool(state.get("richCellKinds")) and all(kind == "android.widget.TextView" for kind in state["richCellKinds"]))
            denied = record("rich-denied-cell", "--es", "richAction", "denied-cell")
            assert denied["richCommit"] is False and denied["source"] == original
            evidence.update(sourceExact=True, view=identity, staleResults=denied["richStale"], typeset=["\\frac{a}{b}", "x\\frac{a}{b}", "x^2+y^2"])
            (args.output / "rich.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            (args.output / "webview.txt").write_bytes(shell("dumpsys", "webviewupdate"))
            print("Android native table edits, stale/denied refusal, local math typesetting and source mappings passed with the mounted editor retained.")
            return
        if args.benchmark_only:
            import hashlib
            source = args.readme.read_bytes()
            expected = hashlib.sha256(source).hexdigest()
            shell("am", "start", "-W", "-n", ACTIVITY)
            shell("am", "force-stop", PACKAGE)
            adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/benchmark.md'", data=source)
            results = []
            for run in range(3):
                shell("am", "force-stop", PACKAGE)
                shell("run-as", PACKAGE, "rm", "-f", "files/benchmark.json")
                shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "benchmark")
                limit = time.monotonic() + 90
                while True:
                    reply = adb("exec-out", "run-as", PACKAGE, "cat", "files/benchmark.json", check=False)
                    if reply.returncode == 0 and reply.stdout.startswith(b"{"):
                        result = json.loads(reply.stdout)
                        break
                    assert time.monotonic() < limit, "Android benchmark did not finish"
                    assert shell("pidof", PACKAGE).strip(), "Android benchmark process exited"
                    time.sleep(.2)
                (args.output / f"run-{run}.json").write_text(json.dumps(result, indent=2) + "\n")
                assert "error" not in result, result
                assert result["sourceExact"] and result["sha256"] == expected and result["inputBytes"] == len(source)
                assert {name: len(values) for name, values in result["samplesMs"].items()} == {
                    "read": 1, "open": 1, "seek": 5, "typing": 5, "undo": 5, "scroll": 5, "resize": 5, "resizeNavigation": 1,
                }
                (args.output / f"run-{run}.png").write_bytes(adb("exec-out", "run-as", PACKAGE, "cat", "files/benchmark.png").stdout)
                for attempt in range(3):
                    memory = adb("shell", "dumpsys", "meminfo", PACKAGE, check=False)
                    if memory.returncode == 0:
                        break
                    (args.output / f"run-{run}-meminfo-error-{attempt}.txt").write_bytes(memory.stdout + memory.stderr)
                    time.sleep(.2)
                memory.check_returncode()
                (args.output / f"run-{run}-meminfo.txt").write_bytes(memory.stdout)
                results.append(result)
            summary = {}
            for name in results[0]["samplesMs"]:
                values = sorted(value for result in results for value in result["samplesMs"][name])
                import math
                summary[name] = {"samplesMs": values, "p50Ms": values[(len(values) - 1) // 2],
                                 "p95Ms": values[math.ceil(len(values) * .95) - 1], "maxMs": values[-1]}
            evidence.update(input=str(args.readme), inputBytes=len(source), sha256=expected, runs=results, operations=summary)
            (args.output / "benchmark.json").write_text(json.dumps(evidence, indent=2) + "\n")
            print(f"Android measured native frame-committed operations on {len(source)} bytes in three fresh processes; exact source retained.")
            return
        if args.accessibility_only:
            traces = {}
            original = "one 😀\r\nsecond café e\u0301\r\n"
            for profile in ("native-accessibility", "accessibility"):
                pid_path = "/data/local/tmp/hick-editor-accessibility-events.pid"
                shell("rm", "-f", pid_path)
                events_log = (args.output / (profile + "-events.txt")).open("wb")
                events = subprocess.Popen([str(args.adb), "-s", args.serial, "shell",
                    "echo $$ > " + pid_path + "; exec uiautomator events"], stdout=events_log, stderr=events_log)
                try:
                    ready = activate(profile)
                    states = [record(profile + "-initial", accept=lambda state: state["accessibility"]["serviceEnabled"])]
                    for label, extras in (
                        ("select", ("--es", "accessibilityAction", "select", "--ei", "from", "4", "--ei", "to", "6")),
                        ("copy", ("--es", "accessibilityAction", "copy")),
                        ("next", ("--es", "accessibilityAction", "next")),
                        ("text", ("--es", "accessibilityAction", "text", "--es", "accessibilityText", "changed🐝café")),
                    ):
                        state = record(profile + "-" + label, *extras)
                        assert state["accessibilityActionResult"], (profile, label, state)
                        assert state["accessibility"]["selection"] == state["selection"]
                        if label == "copy":
                            assert state["clipboard"] == "😀"
                        if label != "text":
                            assert state["source"] == (original if profile == "accessibility" else original.replace("\r\n", "\n"))
                            if profile == "accessibility":
                                text = state["accessibility"]["text"].encode("utf-16-le")
                                mapped = [at + text[:2 * at].decode("utf-16-le").count("\n") for at in state["selection"]]
                                assert state["sourceSelection"] == mapped
                        else:
                            assert state["source"] == "changed🐝café"
                        states.append(state)
                    assert all(state["accessibility"]["editable"] and state["accessibility"]["enabled"] for state in states)
                    traces[profile] = [state["accessibility"] for state in states]
                finally:
                    # Only terminate the remote shell process this invocation recorded.
                    pid = adb("exec-out", "cat", pid_path, check=False).stdout.strip()
                    if pid.isdigit():
                        adb("shell", "kill", "-TERM", pid.decode(), check=False)
                    try:
                        events.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        events.kill()
                        events.wait()
                    events_log.close()
                    (args.output / (profile + "-listener.json")).write_text(json.dumps({
                        "remotePid": pid.decode(), "adbExit": events.returncode,
                    }, indent=2) + "\n")
                events_text = (args.output / (profile + "-events.txt")).read_text(errors="replace")
                assert "TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY" in events_text, events_text
                shell("rm", "-f", "/sdcard/hick-editor-accessibility.xml")
                shell("uiautomator", "dump", "/sdcard/hick-editor-accessibility.xml")
                xml = adb("exec-out", "cat", "/sdcard/hick-editor-accessibility.xml").stdout
                (args.output / (profile + "-hierarchy.xml")).write_bytes(xml)
                import xml.etree.ElementTree as ET
                nodes = [node for node in ET.fromstring(xml).iter("node") if node.get("class") == "android.widget.EditText"]
                assert any(node.get("text") == "changed🐝café" for node in nodes), xml
            assert traces["native-accessibility"] == traces["accessibility"], traces
            for step in ("initial", "select", "copy", "next", "text"):
                assert (args.output / ("native-accessibility-" + step + ".png")).read_bytes() == \
                    (args.output / ("accessibility-" + step + ".png")).read_bytes(), step
            (args.output / "accessibility.json").write_text(json.dumps(traces, ensure_ascii=False, indent=2) + "\n")
            print("Android native accessible text, selections, Copy, movement and replacement matched stock EditText; external hierarchy retained exact Unicode.")
            return
        if args.wrapped_touch_only:
            verify_wrapped_touch(evidence)
            (args.output / "wrapped-touch.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_font_only:
            verify_wrap_font(evidence)
            (args.output / "wrap-font.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_anchor_only:
            verify_wrap_anchor(evidence)
            (args.output / "wrap-anchor.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.wrap_bidi_only:
            verify_wrap_bidi(evidence)
            (args.output / "wrap-bidi.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.large_paste_only:
            original = activate("selection")["source"]
            pieces = original.splitlines(keepends=True)
            prefix = "".join(pieces[:2_000])
            target = len(prefix.encode("utf-16-le")) // 2
            record("paste-caret", "--el", "reveal", str(target),
                   accept=lambda state: state["sourceSelection"] == [target, target])
            pasted = "paste 🐾\r\n" * 5_000
            expected = prefix + pasted + original[len(prefix):]
            caret = target + len(pasted.encode("utf-16-le")) // 2
            applied = record("paste-oversized", "--ez", "largeFixturePaste", "true", "--es", "clipboardAction", "paste")
            assert applied["source"] == expected and applied["sourceSelection"] == [caret, caret]
            assert applied["immediatePasteUnits"] <= 32_768 and applied["windowUnits"] <= 32_768
            undone = record("paste-undo", "--es", "history", "undo")
            assert undone["source"] == original and undone["sourceSelection"] == [target, target]
            print("Verified oversized Android Paste, bounded native text, and exact Undo.")
            return
        if args.wrap_complete_only:
            for profile, prefix in (
                ("wrap-complete", 'send(first, "keep, 😀 intact", /* protected */ next); ' * 470),
                ("wrap-capped", "run(alpha, beta, gamma, delta); " * 1020),
            ):
                original = prefix + "exactTail\r\nFollowing row."
                units = len(prefix.encode("utf-16-le")) // 2
                assert activate(profile)["source"] == original
                layout = record(profile, accept=lambda state: state["nativeRows"] > 100)
                assert layout["windowUnits"] <= 32_768 and "\n  " in layout["wrappedText"], profile
                if profile == "wrap-complete":
                    assert layout["wrappedText"].count('"keep, 😀 intact"') == 470
                else:
                    assert "exactTail" not in layout["wrappedText"]
                reached = record(profile + "-tail", "--el", "reveal", str(units),
                                 accept=lambda state: state["sourceSelection"] == [units] * 2)
                assert reached["windowUnits"] <= 32_768
                record(profile + "-edit", "--es", "wrapCommit", "x",
                       accept=lambda state: state["source"] == prefix + "xexactTail\r\nFollowing row.")
                record(profile + "-undo", "--es", "history", "undo", accept=lambda state: state["source"] == original)
                if profile == "wrap-complete":
                    shown = record("wrap-complete-key-reveal", "--el", "reveal", str(units),
                                   accept=lambda state: state["sourceSelection"] == [units] * 2)
                    key("tap", *map(str, shown["caretHit"]))
                    record("wrap-complete-key-caret", accept=lambda state: state["sourceSelection"] == [units] * 2)
                    key("keyevent", "KEYCODE_X")
                    record("wrap-complete-key-edit",
                           accept=lambda state: state["source"] == prefix + "xexactTail\r\nFollowing row.")
                    record("wrap-complete-key-undo", "--es", "history", "undo",
                           accept=lambda state: state["source"] == original)
                print(f"Android wrapped {units} authored units, preserved the text limit, and edited and restored the source tail.")
            return
        if args.wrap_context_only:
            marker = "alpha,beta," * 16 + "🐝tail"
            assert activate("wrap-context")["source"] == marker + "\r\n"
            intact = "\n" + marker + "\n*/\n"
            caret = 4 + 36_000 * len("quoted, text.\r\n") + 5
            state = record("wrap-context", accept=lambda state:
                           intact in state["wrappedText"] and
                           marker not in state["wrappedText"].split(intact, 1)[1])
            assert state["sourceSelection"] == [caret, caret]
            assert state["source"] == marker + "\r\n"
            print("Android built a large code index without moving the caret or changing CRLF.")
            return
        if args.wrap_only:
            original = ("aa bb cc dddd eeeeee " * 10).rstrip() + "\r\nlast 😀"
            assert activate("wrap-prose")["source"] == original
            ready = record("wrap-prose", accept=lambda state: state["nativeRows"] > 2)
            first = ready["secondRowStart"] - 1
            assert ready["wrappedText"][first] == "\n" and original[first] != "\r"
            for upstream in (True, False):
                edge = "upstream" if upstream else "downstream"
                local = first if upstream else first + 1
                record(f"wrap-affinity-{edge}", "--el", "reveal", str(first),
                       accept=lambda state: state["selection"] == [first + 1] * 2)
                if upstream:
                    key("keyevent", "KEYCODE_DPAD_LEFT")
                initial = record(f"wrap-affinity-hit-{edge}", accept=lambda state:
                                 state["sourceSelection"] == [first] * 2 and state["selection"] == [local] * 2)
                key("tap", *map(str, initial["caretHit"]))
                tapped = record(f"wrap-affinity-tap-{edge}",
                                accept=lambda state: state["selection"] == [local] * 2)
                resized = record(f"wrap-affinity-reflow-{edge}", "--ef", "wrapWidthFraction", "0.998" if upstream else "1.0",
                                 accept=lambda state: state["contentWidth"] != tapped["contentWidth"] and
                                 state["selection"] == [local] * 2)
                assert resized["wrappedText"] == ready["wrappedText"]
                key("keyevent", "KEYCODE_X")
                record(f"wrap-affinity-edit-{edge}", accept=lambda state:
                       state["source"] == original[:first] + "x" + original[first:])
                record(f"wrap-affinity-undo-{edge}", "--es", "history", "undo", accept=lambda state:
                       state["source"] == original and state["sourceSelection"] == [first] * 2 and
                       state["selection"] == [local] * 2)
            before = record("wrap-caret", "--el", "reveal", str(first + 2),
                            accept=lambda state: state["sourceSelection"] == [first + 2] * 2)
            assert before["caretHit"][1] > ready["caretHit"][1]
            key("tap", *map(str, before["caretHit"]))
            key("keyevent", "KEYCODE_X")
            changed = original[:first + 2] + "x" + original[first + 2:]
            record("wrap-edit", accept=lambda state: state["source"] == changed)
            record("wrap-undo", "--es", "history", "undo", accept=lambda state: state["source"] == original)
            record("wrap-boundary", "--el", "reveal", str(first),
                   accept=lambda state: state["sourceSelection"] == [first] * 2)
            key("keyevent", "KEYCODE_DEL")
            removed = original[:first - 1] + original[first:]
            record("wrap-delete", accept=lambda state: state["source"] == removed)
            record("wrap-delete-undo", "--es", "history", "undo",
                   accept=lambda state: state["source"] == original)
            record("wrap-select", "--es", "clipboardAction", "all")
            record("wrap-copy", "--es", "clipboardAction", "copy",
                   accept=lambda state: state["clipboard"] == original)
            inserted = first + 2
            composed = original[:inserted] + "界" + original[inserted:]
            for method, options in (("commit", ()), ("finish", ("--ez", "wrapImeFinish", "true"))):
                record(f"wrap-compose-{method}", "--el", "reveal", str(inserted), "--ez", "wrapIme", "true", *options,
                       accept=lambda state: state["imeHeld"] and not state["composing"] and state["nativeRows"] > 2 and
                       state["source"] == composed)
                record(f"wrap-compose-{method}-undo", "--es", "history", "undo",
                       accept=lambda state: state["source"] == original and state["sourceSelection"] == [inserted] * 2)

            wrapped = "$early$ " + "aa bb cc dddd eeeeee " * 65 + "$late$\r\nlast 😀"
            tail_offset = len(wrapped.encode("utf-16-le")) // 2
            activate("wrap-viewport")
            top = record("wrap-viewport-top", accept=lambda state: "viewport" in state)
            assert top["source"] == wrapped and top["viewport"][:3] == [0, 0, 0]
            assert top["viewport"][3] < wrapped.index("$late$") and top["onscreenEquations"] == ["$early$"]
            tail_view = record("wrap-viewport-tail", "--el", "reveal", str(tail_offset),
                               accept=lambda state: state.get("viewport", [0, 0, 0, 0])[3] == tail_offset)
            first_line, last_line, first_offset, _ = tail_view["viewport"]
            assert (first_line, last_line) == (0, 1) and len("$early$") < first_offset <= wrapped.index("$late$")
            assert tail_view["onscreenEquations"] == ["$late$"] and tail_view["source"] == wrapped

            code = 'send(firstArgument, "keep, 😀 intact", thirdArgument, fourthArgument, last)'
            source = args.readme.read_bytes() * 128 + b"\r\n" + code.encode()
            shell("run-as", PACKAGE, "mkdir", "-p", "files")
            adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/demo.md'", data=source)
            assert activate("wrap-large")["source"] == code
            tail = record("wrap-large", accept=lambda state: '\n  ' in state["wrappedText"])
            projected = tail["wrappedText"].split("send(", 1)[1]
            assert "\n  " in projected and '"keep, 😀 intact"' in projected and tail["windowUnits"] < 65536
            key("keyevent", "KEYCODE_X")
            record("wrap-large-edit", accept=lambda state: state["source"] == "x" + code)
            print(f"Android native wrapping edited a {len(source)}-byte file and kept the bounded viewport.")
            return
        if args.grouped_input_only:
            assert activate("host")["source"] == "a😀\r\nsecond café\r\n"
            result = record("host-grouped-input", "--es", "sourceCommand", "grouped-input")
            assert result["sourceCommandResult"], result
            (args.output / "grouped-input.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print("Verified grouped IME commit, one-step native history and primary-only marked composition.")
            deleted = record("host-grouped-delete", "--es", "sourceCommand", "grouped-delete")
            assert deleted["sourceCommandResult"], deleted
            (args.output / "grouped-delete.json").write_text(json.dumps(deleted, ensure_ascii=False, indent=2) + "\n")
            print("Verified grouped Backspace and IME Forward Delete across graphemes and CRLF.")
            return
        if args.secondary_selection_only:
            assert activate("host")["source"] == "a😀\r\nsecond café\r\n"
            result = record("host-secondary-selections", "--es", "sourceCommand", "secondary-selections")
            assert result["sourceCommandResult"], result
            (args.output / "secondary-selections.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print("Verified painted secondary ranges and carets, an unchanged primary, and stale revision refusal.")
            return
        if args.host_only:
            verify_host_commands(evidence)
            (args.output / "host.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2))
            return
        if args.replicas_only or args.wrapped_replicas_only:
            shell("am", "force-stop", PACKAGE)
            shell("run-as", PACKAGE, "rm", "-f", "files/replicas.json")
            shell("am", "start", "-W", "-n", ACTIVITY, "--es", "profile", "replicas",
                  "--ez", "wrapReplicas", str(args.wrapped_replicas_only).lower())
            result = read("replicas")
            assert "error" not in result, result
            assert result["outgoing"] == [1, 3] and result["top"] > 0 and result["selectedVisible"], result
            assert result["source"].startswith("title 😀\r\n") and result["source"].endswith("tail\r\n"), result
            assert result["selection"][0] > result["selection"][1], result
            assert result["wrapped"] == args.wrapped_replicas_only, result
            (args.output / "replicas.json").write_text(json.dumps(result, indent=2))
            mode = "Wrapped" if args.wrapped_replicas_only else "Mounted"
            print(f"{mode} Compose replicas preserved peer edits through native Undo and Redo, along with selection, scroll and CRLF source.")
            return
        if args.arrows_only:
            verify_arrows(evidence)
            (args.output / "arrows.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.selection_only:
            verify_document_selection(evidence)
            (args.output / "selection.json").write_text(json.dumps(evidence, indent=2))
            return
        if args.long_line_only:
            verify_long_line(evidence)
            (args.output / "long-line.json").write_text(json.dumps(evidence, indent=2))
            return
        for profile in ("native", "rust"):
            activate(profile)
            states = []
            keys = [(), ("keyevent", "KEYCODE_X"), ("keyevent", "KEYCODE_DPAD_LEFT"),
                    ("keycombination", "-t", "80", "KEYCODE_SHIFT_LEFT", "KEYCODE_DPAD_RIGHT"),
                    ("keyevent", "KEYCODE_DEL"), ("keyevent", "KEYCODE_ENTER")]
            for step, event in enumerate(keys):
                if event:
                    key(*event)
                expected = evidence["native"][step] if profile == "rust" else None
                state = record(f"{profile}-{step}", accept=None if expected is None else
                               lambda result: [result["source"], result["selection"]] == expected)
                states.append([state["source"], state["selection"]])
            evidence[profile] = states
        assert evidence["rust"] == evidence["native"], evidence
        assert evidence["rust"][-1][0] == "one\n café 😀\nsecond line\n", evidence
        exact_pixels = sum(
            (args.output / f"native-{step}.png").read_bytes() ==
            (args.output / f"rust-{step}.png").read_bytes()
            for step in range(6)
        )
        evidence["byteIdenticalImages"] = exact_pixels
        assert exact_pixels == len(evidence["native"]), evidence
        print(f"Matched six Android text and selection states with {exact_pixels} byte-identical PNGs.", flush=True)
        if args.native_parity_only:
            (args.output / "native-parity.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
            return

        activate("crlf")
        key("keyevent", "KEYCODE_X")
        key("keyevent", "KEYCODE_ENTER")
        assert record("crlf")["source"] == "ax\r\n\r\nb\r\n"
        assert record("crlf-action-undo", "--es", "history", "undo")["source"] == "ax\r\nb\r\n"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        undone = record("crlf-key-undo", accept=lambda state: state["source"] == "a😀\r\nb\r\n")
        assert undone["source"] == "a😀\r\nb\r\n" and undone["selection"] == [1, 3], undone
        redone = record("crlf-action-redo", "--es", "history", "redo")
        assert redone["source"] == "ax\r\nb\r\n" and redone["selection"] == [2, 2], redone
        refused = record("crlf-read-only", "--ez", "readOnly", "true", "--es", "history", "undo")
        assert refused["source"] == "ax\r\nb\r\n", refused
        print("Replaced a supplementary character and preserved CRLF.", flush=True)

        source = args.readme.read_bytes() * 128 + b"\nAndroid workload end"
        shell("run-as", PACKAGE, "mkdir", "-p", "files")
        adb("shell", "-T", f"run-as {PACKAGE} sh -c 'cat > files/demo.md'", data=source)
        size = int(shell("run-as", PACKAGE, "wc", "-c", "files/demo.md").split()[0])
        assert size == len(source), f"Fixture transfer has {size} of {len(source)} bytes"
        large = activate("large")
        assert large["tailVisible"] and large["windowUnits"] <= 32768, large
        key("tap", *map(str, large["caretHit"]))
        record("large-tapped", accept=lambda state: state["focused"] and state["sourceSelection"] == large["sourceSelection"])
        key("keyevent", "KEYCODE_X")
        tail = record("large-tail", accept=lambda state: state["source"] == "xAndroid workload end")
        assert tail["source"] == "xAndroid workload end", tail
        assert not record("large-away", "--ez", "away", "true")["tailVisible"]
        key("keyevent", "KEYCODE_Y")
        tail = record("large-return", accept=lambda state: state["source"] == "xyAndroid workload end")
        assert tail["source"] == "xyAndroid workload end", tail
        assert tail["windowUnits"] <= 32768, tail
        assert not record("large-away-for-undo", "--ez", "away", "true")["tailVisible"]
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        undone = record("large-undo", accept=lambda state: state["source"] == "xAndroid workload end")
        assert undone["source"] == "xAndroid workload end" and undone["tailVisible"], undone
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        assert record("large-undo-first")["source"] == "Android workload end"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Y")
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_SHIFT_LEFT", "KEYCODE_Z")
        assert record("large-redo")["source"] == "xyAndroid workload end"
        key("keycombination", "-t", "80", "KEYCODE_CTRL_LEFT", "KEYCODE_Z")
        key("keyevent", "KEYCODE_Z")
        assert record("large-new-branch", "--es", "history", "redo")["source"] == "xzAndroid workload end"
        print("Verified exact Android undo and redo across viewport windows.", flush=True)
        print(f"Edited {len(source)} bytes with a {large['windowUnits']}-unit native window "
              f"and resumed the parked caret. Mount plus tail preparation {large['initialRenderMs']:.2f} ms.")
        evidence["large"] = large

        verify_long_line(evidence)
        verify_document_selection(evidence)
        verify_host_commands(evidence)
        (args.output / "trace.json").write_text(json.dumps(evidence, ensure_ascii=False, indent=2) + "\n")
        (args.output / "screen.png").write_bytes(adb("exec-out", "screencap", "-p").stdout)
    finally:
        active_error = sys.exc_info()[0] is not None
        for attempt in range(3):
            cleanup = adb("shell", "am", "force-stop", PACKAGE, check=False)
            if cleanup.returncode == 0:
                break
            time.sleep(.2)
        if cleanup.returncode:
            print("Android fixture cleanup failed: " + cleanup.stderr.decode(errors="replace"), file=sys.stderr)
            if not active_error:
                cleanup.check_returncode()


if __name__ == "__main__":
    main()
