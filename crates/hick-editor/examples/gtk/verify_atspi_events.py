import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time

def run_private(binary, out, xvfb, timeout):
    out.mkdir(exist_ok=False)
    receipt = {'binary': str(binary), 'binarySha256': hashlib.sha256(binary.read_bytes()).hexdigest(), 'timeoutSeconds': timeout, 'backend': 'X11', 'renderer': 'cairo', 'accessibility': 'AT-SPI'}
    began = time.monotonic()
    code = 1

    def save():
        receipt['elapsedSeconds'] = time.monotonic() - began
        (out / 'run.json').write_text(json.dumps(receipt, indent=2) + '\n')
    with (out / 'xvfb.log').open('wb') as log:
        display = subprocess.Popen([xvfb, '-displayfd', '1', '-screen', '0', '1280x900x24', '-nolisten', 'tcp'], stdout=subprocess.PIPE, stderr=log, text=True, start_new_session=True)
        try:
            number = display.stdout.readline().strip()
            assert number.isdecimal(), 'Xvfb did not publish a display'
            receipt.update(display=':' + number, xvfbPid=display.pid)
            env = dict(os.environ, DISPLAY=':' + number, GDK_BACKEND='x11', GTK_A11Y='atspi', GTK_IM_MODULE='simple', GSK_RENDERER='cairo', GTK_USE_PORTAL='0', GIO_USE_PORTALS='0', XDG_SESSION_TYPE='x11')
            for name in ('WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS', 'AT_SPI_BUS_ADDRESS'):
                env.pop(name, None)
            with (out / 'driver.log').open('wb') as driver_log:
                driver = subprocess.Popen(['dbus-run-session', '--', sys.executable, str(Path(__file__).resolve()), str(binary), str(out), '--driver'], env=env, stdout=driver_log, stderr=subprocess.STDOUT, start_new_session=True)
                receipt.update(driverPid=driver.pid, status='running')
                save()
                try:
                    code = driver.wait(timeout=timeout)
                    receipt['timedOut'] = False
                except subprocess.TimeoutExpired:
                    receipt['timedOut'] = True
                    os.killpg(driver.pid, signal.SIGTERM)
                    try:
                        code = driver.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        os.killpg(driver.pid, signal.SIGKILL)
                        code = driver.wait(timeout=5)
                receipt['terminalExit'] = code
        finally:
            if display.poll() is None:
                display.terminate()
            try:
                display.wait(timeout=5)
            except subprocess.TimeoutExpired:
                display.kill()
                display.wait(timeout=5)
            receipt.update(xvfbExit=display.returncode, status='complete' if 'terminalExit' in receipt else 'setup-failed')
            save()
    print('External GTK native exit', code, 'timedOut', receipt.get('timedOut', False))
    return code
def drive(binary, out):
    import gi
    gi.require_version('Atspi', '2.0')
    from gi.repository import Atspi, GLib
    Atspi.set_timeout(2000, 2000)
    context = GLib.MainContext.default()
    events = []
    active_pid = None

    def pump():
        while context.pending():
            context.iteration(False)

    def drain(seconds=0.2):
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            pump()
            time.sleep(0.005)

    def until(fn, description):
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            pump()
            result = fn()
            if result:
                return result
            time.sleep(0.02)
        raise RuntimeError(description)

    def walk(node):
        yield node
        for i in range(node.get_child_count()):
            child = node.get_child_at_index(i)
            if child:
                yield from walk(child)

    def event_callback(event, *unused):
        if active_pid is None:
            return
        try:
            if event.source.get_process_id() == active_pid:
                events.append({'type': event.type, 'detail1': event.detail1, 'detail2': event.detail2, 'data': str(event.any_data)})
        except Exception as error:
            events.append({'callbackError': str(error)})
    listener = Atspi.EventListener.new(event_callback)
    for kind in ['object:text-changed', 'object:text-selection-changed', 'object:text-caret-moved']:
        assert listener.register(kind), kind
    results = {}
    passed = True
    for profile in ['stock-wide-wrapped', 'rust-wide-wrapped']:
        directory = out / profile
        log = (out / (profile + '.log')).open('wb')
        proc = subprocess.Popen([str(binary), '--ime-client', profile, str(directory)], stdout=log, stderr=log)
        serial = 0
        try:
            until(lambda: (directory / 'ready.json').exists() or proc.poll() is not None, 'client startup')
            assert proc.poll() is None, (profile, proc.returncode)

            def find():
                for node in walk(Atspi.get_desktop(0)):
                    if node.get_process_id() == proc.pid and node.get_role() == Atspi.Role.TEXT:
                        return node
            node = until(find, 'external native text interface unavailable')
            active_pid = proc.pid

            def snapshot():
                nonlocal serial
                serial += 1
                temp = directory / 'command.tmp'
                temp.write_text(f'[command]\nserial={serial}\naction=snapshot\n')
                temp.replace(directory / 'command.ini')
                path = directory / f'state-{serial}.json'
                until(path.exists, 'native source snapshot')
                return json.loads(path.read_text())
            initial = snapshot()
            source = initial['source']
            display = source.replace('\r\n', '\n')
            q = display.rfind('second line') + 6
            raw = source.rfind('second line') + 6
            window = json.loads((directory / 'ready.json').read_text())['window']
            subprocess.run(['xdotool', 'windowfocus', '--sync', str(window)], check=True)
            drain(0.4)
            assert Atspi.Text.get_text(node, 0, -1) == display, (profile, 'initial whole text')
            actions = []

            def record(name, begin, expected, expected_caret):
                drain(0.25)
                state = snapshot()
                observed = Atspi.Text.get_text(node, 0, -1)
                caret = Atspi.Text.get_caret_offset(node)
                assert state['source'] == expected, (profile, name, 'authored source mismatch')
                assert observed == expected.replace('\r\n', '\n'), (profile, name, 'accessible whole text mismatch')
                assert caret == expected_caret, (profile, name, 'accessible caret mismatch', caret, expected_caret)
                source_at = 0
                for _ in range(expected_caret):
                    source_at += 2 if expected.startswith('\r\n', source_at) else 1
                units = len(expected[:source_at].encode('utf-16-le')) // 2
                assert state['anchor'] == units and state['caret'] == units, (profile, name, 'authored UTF-16 selection mismatch')
                batch = events[begin:]
                changes = [e for e in batch if e.get('type', '').startswith('object:text-changed')]
                entry = {'action': name, 'events': batch, 'changes': changes, 'sourceState': state, 'accessibleCaret': caret, 'accessibleScalars': len(observed)}
                actions.append(entry)
                return changes
            begin = len(events)
            assert Atspi.Text.set_caret_offset(node, q), (profile, 'tail caret refused')
            until(lambda: Atspi.Text.get_caret_offset(node) == q, 'tail caret did not settle')
            remount = record('tail-remount', begin, source, q)
            profile_pass = not remount
            expected = source[:raw] + 'x' + source[raw:]
            for key, name, after, caret, kind in [('x', 'insert', expected, q + 1, 'insert'), ('ctrl+z', 'undo', source, q, 'delete'), ('ctrl+shift+z', 'redo', expected, q + 1, 'insert')]:
                begin = len(events)
                subprocess.run(['xdotool', 'key', '--clearmodifiers', key], check=True)
                batch = record(name, begin, after, caret)
                correct = len(batch) == 1 and batch[0]['type'].endswith(':' + kind) and (batch[0]['detail1'] == q) and (batch[0]['detail2'] == 1) and (batch[0]['data'] == 'x')
                actions[-1]['eventMatchesStockEdit'] = correct
                profile_pass = correct and profile_pass
            results[profile] = {'pid': proc.pid, 'role': node.get_role_name(), 'targetScalar': q, 'actions': actions, 'matches': profile_pass}
            passed = profile_pass and passed
            (out / 'result.json').write_text(json.dumps(results, ensure_ascii=False, indent=2) + '\n')
        finally:
            active_pid = None
            if proc.poll() is None:
                serial += 1
                temp = directory / 'command.tmp'
                temp.write_text(f'[command]\nserial={serial}\naction=quit\n')
                temp.replace(directory / 'command.ini')
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.terminate()
                    try:
                        proc.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait(timeout=5)
            log.close()
            if profile in results:
                results[profile]['terminalExit'] = proc.returncode
            (out / 'result.json').write_text(json.dumps(results, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps({k: {'matches': v['matches'], 'changesPerAction': [len(a['changes']) for a in v['actions']]} for k, v in results.items()}))
    return 0 if passed and all((v['terminalExit'] == 0 for v in results.values())) else 1

def main():
    parser = argparse.ArgumentParser(description='Compare stock and embedded GTK text events through external AT-SPI')
    parser.add_argument('binary', type=Path, help='GTK verifier built against GTK 4.22 or newer')
    parser.add_argument('directory', type=Path, help='new receipt directory')
    parser.add_argument('--xvfb', default=shutil.which('Xvfb'), help='Xvfb executable, including a pinned SDK path')
    parser.add_argument('--timeout', type=int, default=90)
    parser.add_argument('--driver', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    binary, out = (args.binary.resolve(), args.directory.resolve())
    if args.driver:
        return drive(binary, out)
    if not args.xvfb:
        parser.error('Xvfb is unavailable; supply --xvfb PATH')
    if args.timeout <= 0:
        parser.error('--timeout must be positive')
    return run_private(binary, out, args.xvfb, args.timeout)
if __name__ == '__main__':
    raise SystemExit(main())
