"""Drive real IBus composition through a private X11 server and mounted native controls."""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import signal
import shlex
import subprocess
import sys
import tempfile
import time
import traceback
import xml.etree.ElementTree as ET


def stop(process):
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            process.wait(timeout=5)
            return
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait(timeout=5)


def until(predicate, process, message, seconds=15):
    deadline = time.monotonic() + seconds
    while True:
        value = predicate()
        if value:
            return value
        if process.poll() is not None:
            raise RuntimeError(f"{message}: process exited {process.returncode}")
        if time.monotonic() >= deadline:
            raise TimeoutError(message)
        time.sleep(0.04)


def raw_key_count(args):
    return (args.output / "xinput.log").read_text().count("RawKeyPress") if args.anthy else 0


def outer(args):
    args.output.mkdir()
    with (args.output / "xvfb.log").open("wb") as log:
        display = subprocess.Popen([str(args.xvfb), "-displayfd", "1", "-screen", "0", "1280x900x24",
            "-nolisten", "tcp", "-noreset"], stdout=subprocess.PIPE, stderr=log, text=True, start_new_session=True)
        try:
            number = display.stdout.readline().strip()
            assert number.isdecimal(), "Xvfb did not allocate a private display"
            runtime = args.output / "runtime"
            runtime.mkdir(mode=0o700)
            environment = dict(os.environ, XDG_CONFIG_HOME=str(args.output / "config"),
                XDG_CACHE_HOME=str(args.output / "cache"), XDG_DATA_HOME=str(args.output / "data"),
                XDG_RUNTIME_DIR=str(runtime), QT_NO_XDG_DESKTOP_PORTAL="1",
                GTK_USE_PORTAL="0", GIO_USE_PORTALS="0", XDG_CURRENT_DESKTOP="",
                XDG_SESSION_DESKTOP="", XDG_SESSION_TYPE="x11",
                DISPLAY=":" + number, HICKORY_IME_OWNED_DISPLAY=":" + number,
                HICKORY_IME_HOST_BUS=os.environ.get("DBUS_SESSION_BUS_ADDRESS", ""),
                GI_TYPELIB_PATH=str(args.ibus / "usr/lib/x86_64-linux-gnu/girepository-1.0"))
            environment.pop("WAYLAND_DISPLAY", None)
            result = subprocess.run(["dbus-run-session", "--", sys.executable, str(Path(__file__).resolve()),
                str(args.editor), str(args.ibus), str(args.xvfb), str(args.output), "--frontend", args.frontend,
                *(["--room-host", str(args.room_host)] if args.room_host else []),
                *(["--anthy", str(args.anthy)] if args.anthy else []),
                *(["--wide-only"] if args.wide_only else []),
                *(["--wrapped-wide"] if args.wrapped_wide else []),
                *(["--wide-profile", args.wide_profile] if args.wide_profile else []), "--inside"], env=environment)
            return result.returncode
        finally:
            stop(display)


def inside(args):
    assert os.environ.get("HICKORY_IME_OWNED_DISPLAY") == os.environ.get("DISPLAY"), "Use the private-display entry point"
    assert os.environ.get("DBUS_SESSION_BUS_ADDRESS") != os.environ.get("HICKORY_IME_HOST_BUS"), "Use a private session bus"
    import gi
    gi.require_version("IBus", "1.0")
    from gi.repository import IBus
    component = args.output / "components"
    component.mkdir()
    data = ET.parse("/usr/share/ibus/component/simple.xml")
    data.getroot().find("exec").text = shlex.quote(str(args.ibus / "usr/libexec/ibus-engine-simple"))
    data.write(component / "simple.xml", encoding="utf-8", xml_declaration=True)
    anthy_command = None
    if args.anthy:
        path = Path(__file__).with_name("verify_ime_anthy.py")
        spec = importlib.util.spec_from_file_location("hickory_ime_anthy", path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        anthy_command = module.prepare(args)
    engine_name = "anthy" if args.anthy else "xkb:us::eng"
    with tempfile.TemporaryDirectory(prefix="hickory-ime-") as runtime, (args.output / "ibus.log").open("wb") as log:
        address = "unix:path=" + runtime + "/bus"
        os.environ.update(IBUS_ADDRESS=address, IBUS_COMPONENT_PATH=str(component),
            XDG_CONFIG_HOME=str(args.output / "config"), XDG_CACHE_HOME=str(args.output / "cache"),
            QT_QPA_PLATFORM="xcb", QT_IM_MODULE="ibus", XMODIFIERS="@im=ibus",
            GDK_BACKEND="x11", GTK_IM_MODULE="ibus", GSK_RENDERER="cairo",
            QT_NO_XDG_DESKTOP_PORTAL="1", QT_QPA_PLATFORMTHEME="", XDG_CURRENT_DESKTOP="",
            QT_LOGGING_RULES="qt.qpa.input.methods=true")
        os.environ["PATH"] = str(args.ibus / "usr/bin") + os.pathsep + os.environ["PATH"]
        os.environ.pop("IBUS_USE_PORTAL", None)
        os.environ.pop("WAYLAND_DISPLAY", None)
        daemon = subprocess.Popen([str(args.ibus / "usr/bin/ibus-daemon"),
            "--panel", shlex.quote(str(args.ibus / "usr/libexec/ibus-ui-gtk3")),
            "--emoji-extension", shlex.quote(str(args.ibus / "usr/libexec/ibus-extension-gtk3")),
            "--config", shlex.quote(str(args.ibus / "usr/libexec/ibus-dconf")), "--address", address, "--cache", "none"],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        anthy_process = None
        raw_process, raw_stream = None, None
        try:
            # IBus.Bus is a singleton. Construct it only after the socket exists,
            # rather than leaving the first failed connection waiting for a GLib loop.
            until(lambda: Path(runtime, "bus").exists(), daemon, "IBus socket did not become ready")
            IBus.init()
            bus = IBus.Bus.new()
            assert bus.is_connected(), "IBus did not connect to its private address"
            assert any(engine.get_name() == engine_name for engine in bus.list_engines())
            if anthy_command:
                anthy_process = subprocess.Popen(anthy_command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
                until(lambda: bus.name_has_owner("org.freedesktop.IBus.Anthy"), anthy_process, "The packaged Anthy factory did not register")
            assert bus.set_global_engine(engine_name), "The requested stock input engine did not activate"
            until(lambda: bus.name_has_owner("org.freedesktop.IBus.Panel"), daemon, "The stock IBus panel did not become ready")
            until(lambda: bus.name_has_owner("org.freedesktop.IBus.Config"), daemon, "The private IBus config service did not become ready")
            # Qt reads the address-file protocol, not the library's IBUS_ADDRESS
            # variable. Give it the same owned socket and verified daemon PID.
            address_file = args.output / "ibus-address"
            address_file.write_text(f"IBUS_ADDRESS={address}\nIBUS_DAEMON_PID={daemon.pid}\n")
            os.environ["IBUS_ADDRESS_FILE"] = str(address_file)
            if args.anthy:
                raw_stream = (args.output / "xinput.log").open("wb")
                raw_process = subprocess.Popen(["stdbuf", "-oL", str(args.anthy / "usr/bin/xinput"), "test-xi2", "--root"],
                    stdout=raw_stream, stderr=subprocess.STDOUT, start_new_session=True)
                until(lambda: "Virtual core XTEST keyboard" in (args.output / "xinput.log").read_text(), raw_process, "The owned raw-key observer did not initialize")
                # Probe readiness before mounting any editor; no source receives it.
                subprocess.run(["xdotool", "key", "Shift_L"], check=True)
                until(lambda: raw_key_count(args) > 0, raw_process, "The owned raw-key observer did not see its server probe")
            records = []
            profiles = ["stock-wide", "rust-wide"] if args.wide_only else ["stock", "rust", "rust-prose", "rust-code"]
            if args.wide_profile: profiles = [args.wide_profile + "-wide"]
            if args.wrapped_wide: profiles = [profile + "-wrapped" for profile in profiles]
            for profile in profiles:
                for scenario in ["cancel", "commit"]:
                    records.append(replay(args, bus, profile, scenario))
            if args.room_host:
                path = Path(__file__).resolve().parent.parent / "gtk/verify_ime_room.py"
                spec = importlib.util.spec_from_file_location("hickory_gtk_ime_room", path)
                module = importlib.util.module_from_spec(spec)
                spec.loader.exec_module(module)
                module.run(args, bus, until, stop)
            result = {"engine": bus.get_global_engine().get_name(), "display": os.environ["DISPLAY"], "frontend": args.frontend, "cases": records}
            (args.output / "ime.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            print(f"Real IBus/X11 composition, cancellation, commit and history passed for {len(profiles)} {args.frontend} profiles.", flush=True)
        finally:
            if raw_process is not None: stop(raw_process)
            if raw_stream is not None: raw_stream.close()
            if anthy_process is not None: stop(anthy_process)
            stop(daemon)


def source_slice(text, start, end):
    return text.encode("utf-16-le")[start * 2:end * 2].decode("utf-16-le")


def source_replace(text, start, end, inserted):
    encoded = text.encode("utf-16-le")
    return (encoded[:start * 2] + inserted.encode("utf-16-le") + encoded[end * 2:]).decode("utf-16-le")


def replay(args, bus, profile, scenario):
    directory = args.output / (profile + "-" + scenario)
    stock = profile.startswith("stock")
    before_context = bus.current_input_context()
    launched = time.monotonic()
    timeout = 90 if args.wide_only and stock else 15
    with (args.output / (directory.name + ".log")).open("wb") as log:
        client = subprocess.Popen([str(args.editor), "--ime-client", profile, str(directory)],
            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        serial = 0
        def command(action="snapshot"):
            nonlocal serial
            serial += 1
            temporary = directory / "command.tmp"
            if args.frontend == "gtk":
                temporary.write_text(f"[command]\nserial={serial}\naction={action}\n")
                temporary.replace(directory / "command.ini")
            else:
                temporary.write_text(json.dumps({"serial": serial, "action": action}))
                temporary.replace(directory / "command.json")
            if action == "quit":
                return
            state = directory / f"state-{serial}.json"
            until(state.exists, client, f"No {profile}/{scenario} receipt {serial}", timeout)
            return json.loads(state.read_text())
        def wait(predicate, label):
            latest = None
            def read():
                nonlocal latest
                latest = command()
                return latest if predicate(latest) else None
            try:
                return until(read, client, f"{profile}/{scenario} did not reach {label}", timeout)
            except BaseException:
                (directory / "last-state.json").write_text(json.dumps(latest, ensure_ascii=False, indent=2) + "\n")
                raise
        def wide_pan_mounted(state):
            text = state["nativeText"]
            native_units = len(text.encode("utf-16-le")) // 2
            if not 256 <= native_units <= 512:
                return False
            first = state["source"].find(text)
            if first < 0 or state["source"].find(text, first + 1) >= 0:
                return False
            start = len(state["source"][:first].encode("utf-16-le")) // 2
            return start <= 90000 < start + native_units and start + state["visibleNativeUtf16"] == 90000

        def key(sequence):
            subprocess.run(["xdotool", "key", "--clearmodifiers", sequence], check=True)
        def type_hex(text):
            subprocess.run(["xdotool", "type", "--clearmodifiers", "--delay", "60", text], check=True)
        try:
            ready = directory / "ready.json"
            until(ready.exists, client, "Native IME client did not mount", 90 if args.wide_only else 15)
            ready_seconds = time.monotonic() - launched
            (directory / "launch.json").write_text(json.dumps({"readySeconds": ready_seconds}) + "\n")
            info = json.loads(ready.read_text())
            subprocess.run(["xdotool", "windowfocus", "--sync", str(info["window"])], check=True)
            initial = command("select")
            if args.wrapped_wide:
                if not stock:
                    initial = wait(lambda state: state["sourceHead"] is not None and state["sourceHead"] > 0 and state["contextScalars"] > 0, "admitted wrapped context")
                assert initial["visualRows"] > initial["logicalRows"], "Wrapped IME did not mount wrapped rows"
            (directory / "context-before.json").write_text(json.dumps({"before": before_context, "current": bus.current_input_context(), "focused": initial["focused"]}, indent=2) + "\n")
            maps = Path(f"/proc/{client.pid}/maps").read_text()
            (directory / "input-plugin.txt").write_text("\n".join(line for line in maps.splitlines() if "inputcontext" in line or "libim-ibus" in line))
            context = until(lambda: bus.current_input_context() if bus.current_input_context() != before_context else None,
                client, "The native client did not focus an IBus input context")
            assert bus.get_global_engine().get_name() == ("anthy" if args.anthy else "xkb:us::eng")
            until(bus.is_global_engine_enabled, client, "The focused IBus engine did not enable")
            plugin = "libibusplatforminputcontextplugin.so" if args.frontend == "qt" else "libim-ibus.so"
            assert plugin in maps, "The native IBus module was not loaded"
            (directory / "input-context.json").write_text(json.dumps({"path": context, "engine": bus.get_global_engine().get_name(),
                "enabled": bus.is_global_engine_enabled(), "pluginLoaded": True}, indent=2) + "\n")
            start, end = info.get("selectionStart", 4), info.get("selectionEnd", 8)
            assert initial["focused"] and [initial["anchor"], initial["caret"]] == [start, end]
            original = info["source"]
            assert source_slice(original, start, end) == "café", "The native fixture selected the wrong source word"
            normalize = lambda text: text.replace("\r\n", "\n") if stock else text
            assert initial["source"] == normalize(original)
            if profile in ["rust-prose", "rust-code"]:
                wrapped = initial["nativeText"].count("\n") > original.count("\n") if args.frontend == "qt" else initial["visualRows"] > initial["logicalRows"]
                assert wrapped, "The IME profile did not actually wrap"
            raw_before = raw_key_count(args)
            candidate = "日本" if args.anthy else "🐝"
            if args.anthy:
                type_hex("nihon")
                phonetic = wait(lambda state: state["events"] and state["events"][-1]["preedit"] in ["にほん", "にほn"], "Japanese phonetic preedit")
                if not stock:
                    assert phonetic["source"] == original and [phonetic["anchor"], phonetic["caret"]] == [start, end], "Japanese phonetic preedit escaped into source or selection"
                key("space")
                pending = wait(lambda state: state["events"] and state["events"][-1]["preedit"] == candidate, "Japanese conversion preedit")
            else:
                code = "20ac" if scenario == "cancel" else "1f41d"
                key("ctrl+shift+u")
                type_hex(code)
                pending = wait(lambda state: state["events"] and state["events"][-1]["preedit"].lower().endswith(code), "service preedit")
            assert pending["control"] == initial["control"]
            if not stock:
                assert pending["source"] == original, "Service preedit escaped into authored source"
                assert [pending["anchor"], pending["caret"]] == [start, end], "Service preedit lost the source selection"
            if args.wrapped_wide:
                resized = command("resize")
                assert resized["width"] == 640
                if not stock:
                    assert resized["source"] == original and [resized["anchor"], resized["caret"]] == [start, end]
                    assert resized["nativeText"] == pending["nativeText"], "Resize remounted composing wrapped text"
                    assert resized["control"] == initial["control"]
            if args.wide_only and not args.wrapped_wide:
                resized = command("pan-resize")
                assert resized["width"] == 640, "The live IME resize did not reach native allocation"
                if not stock:
                    assert resized["source"] == original and [resized["anchor"], resized["caret"]] == [start, end]
                    assert resized["nativeText"] == pending["nativeText"], "Panning remounted the composing native text"
                    assert resized["control"] == initial["control"] and resized["sourceColumn"] == 90000
            if scenario == "cancel":
                key("Escape")
                if args.anthy: key("Escape")
                final = wait(lambda state: state["events"] and not state["events"][-1]["preedit"], "cancelled preedit")
                if not stock:
                    assert final["source"] == original and [final["anchor"], final["caret"]] == [start, end], "Cancel lost source or selection"
                else:
                    assert final["source"] in [normalize(original), normalize(source_replace(original, start, end, ""))], "Unexpected stock cancellation source"
                if args.wide_only and not args.wrapped_wide and not stock:
                    final = wait(lambda state: state["sourceColumn"] >= 89900 and wide_pan_mounted(state), "mounted deferred pan after cancellation")
                    assert final["source"] == original and [final["anchor"], final["caret"]] == [start, end]
                undos = 0
            else:
                key("Return")
                expected = source_replace(original, start, end, candidate)
                final = wait(lambda state: state["source"] == normalize(expected), "candidate commit")
                if args.frontend == "qt":
                    assert [event["commit"] for event in final["events"] if event["commit"]] == [candidate]
                else:
                    assert candidate in final["insertions"], "The native GTK buffer did not receive the candidate"
                if args.wide_only and not args.wrapped_wide and not stock:
                    final = wait(lambda state: state["sourceColumn"] >= 89900 and wide_pan_mounted(state), "mounted deferred pan after commit")
                    assert final["source"] == expected
                key("ctrl+z")
                undone = command()
                undos = 1
                while stock and undone["source"] != normalize(original) and undos < 3:
                    key("ctrl+z"); undone = command(); undos += 1
                assert undone["source"] == normalize(original), "Service commit Undo did not restore exact source"
                if not stock:
                    assert [undone["anchor"], undone["caret"]] == [start, end], "Service Undo lost the selected source range"
                for _ in range(undos): key("ctrl+shift+z")
                final = wait(lambda state: state["source"] == normalize(expected), "candidate Redo")
            assert final["control"] == initial["control"]
            raw_keys = raw_key_count(args) - raw_before
            if args.anthy:
                assert raw_keys > 0, "No raw server key event reached the owned X11 display"
            else:
                assert any(event.get("spontaneous", event.get("serverEvent", False)) for event in final["keys"]), "No server key event arrived"
            result = {"profile": profile, "scenario": scenario, "readySeconds": ready_seconds, "source": final["source"], "anchor": final["anchor"],
                "caret": final["caret"], "undoCommands": undos, "events": final["events"], "rawKeyPresses": raw_keys,
                "widgetKeyPresses": len(final["keys"])}
            (directory / "result.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n")
            command("quit")
            assert client.wait(timeout=5) == 0
            return result
        finally:
            stop(client)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ["editor", "ibus", "xvfb", "output"]:
        parser.add_argument(name, type=Path)
    parser.add_argument("--frontend", choices=["qt", "gtk"], default="qt")
    parser.add_argument("--room-host", type=Path, help="Also replay native composition with two processes on this workspace host")
    parser.add_argument("--anthy", type=Path, help="Use an extracted Japanese Anthy SDK instead of Simple Unicode entry")
    parser.add_argument("--wide-only", action="store_true", help="Stock/source composition on an oversized row with deferred pan and resize")
    parser.add_argument("--wrapped-wide", action="store_true", help="GTK oversized wrapped composition and resize with admitted row context")
    parser.add_argument("--wide-profile", choices=["stock", "rust"], help="Select one oversized fixture for focused diagnosis")
    parser.add_argument("--inside", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.wrapped_wide and (not args.wide_only or args.frontend != "gtk"):
        parser.error("--wrapped-wide requires --wide-only --frontend gtk")
    if args.wide_only and args.room_host:
        parser.error("--wide-only requires standalone clients")
    if args.wide_profile and not args.wide_only:
        parser.error("--wide-profile requires --wide-only")
    for name in ["editor", "ibus", "xvfb", "output"]:
        setattr(args, name, getattr(args, name).resolve())
    if args.anthy:
        args.anthy = args.anthy.resolve()
    if args.room_host:
        args.room_host = args.room_host.resolve()
    if not args.inside and args.output.exists():
        parser.error("Use a new output directory")
    try:
        if args.inside:
            inside(args)
            return 0
        return outer(args)
    except BaseException:
        if args.output.exists():
            (args.output / "failure.txt").write_text(traceback.format_exc())
        raise


if __name__ == "__main__":
    sys.exit(main())
