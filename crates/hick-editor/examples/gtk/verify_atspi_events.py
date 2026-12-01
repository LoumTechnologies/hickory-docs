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

def run_private(binary, out, xvfb, timeout, text_case, fixture):
    out.mkdir(exist_ok=False)
    receipt = {'binary': str(binary), 'binarySha256': hashlib.sha256(binary.read_bytes()).hexdigest(), 'timeoutSeconds': timeout, 'backend': 'X11', 'renderer': 'cairo', 'accessibility': 'AT-SPI', 'textCase': text_case, 'fixture': fixture}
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
                driver = subprocess.Popen(['dbus-run-session', '--', sys.executable, str(Path(__file__).resolve()), str(binary), str(out), '--driver', '--text-case', text_case, '--fixture', fixture], env=env, stdout=driver_log, stderr=subprocess.STDOUT, start_new_session=True)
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
def drive(binary, out, text_case, fixture):
    import gi
    gi.require_version('Atspi', '2.0')
    from gi.repository import Atspi, GLib
    Atspi.set_timeout(2000, 2000)
    payload, input_key = {'ascii': ('x', 'x'), 'astral': ('🐝', 'U1f41d'), 'combining': ('\u0301', 'U0301'), 'newline': ('\n', 'Return')}[text_case]
    stock_selections = {}
    stock_head_attributes = {}
    stock_word_ranges = {}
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
    profiles = ['stock-lines-wrapped', 'rust-lines-wrapped'] if fixture == 'lines' else ['stock-wide-wrapped', 'rust-wide-wrapped']
    for profile in profiles:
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

            def analysis_ready():
                node.clear_cache()
                return not node.get_state_set().contains(Atspi.StateType.BUSY)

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
            assert initial['nativeText'], (profile, 'native source hidden while capability loads')
            until(lambda: Atspi.Text.get_text(node, 0, -1) == display and analysis_ready(), 'whole-source accessibility did not become ready')
            actions = []
            query_pass = True

            def record(name, begin, expected, expected_caret=None, expected_anchor=None):
                nonlocal query_pass
                drain(0.25)
                until(analysis_ready, 'source analysis remained busy')
                state = snapshot()
                observed = Atspi.Text.get_text(node, 0, -1)
                caret = Atspi.Text.get_caret_offset(node)
                assert state['source'] == expected, (profile, name, 'authored source mismatch')
                assert observed == expected.replace('\r\n', '\n'), (profile, name, 'accessible whole text mismatch')
                def source_scalar(units):
                    encoded = expected.encode('utf-16-le')
                    assert 0 <= units <= len(encoded) // 2, 'Native selection is outside source'
                    prefix = encoded[:units * 2].decode('utf-16-le')
                    assert not (prefix.endswith('\r') and expected[len(prefix):].startswith('\n')), 'Native selection splits CRLF'
                    return len(prefix) - prefix.count('\r\n')
                selected = (source_scalar(state['anchor']), source_scalar(state['caret']))
                assert caret == selected[1], (profile, name, 'accessible/source caret disagreement')
                if expected_caret is not None:
                    desired = (expected_caret if expected_anchor is None else expected_anchor, expected_caret)
                    assert selected == desired, (profile, name, 'authored UTF-16 selection mismatch', selected, desired)
                if profile.startswith('stock'):
                    stock_selections[name] = selected
                else:
                    assert selected == stock_selections[name], (profile, name, 'directed selection differs from stock', selected, stock_selections[name])
                ranges = []
                for index in range(Atspi.Text.get_n_selections(node)):
                    span = Atspi.Text.get_selection(node, index)
                    ranges.append([span.start_offset, span.end_offset])
                assert ranges == ([list(sorted(selected))] if selected[0] != selected[1] else []), (profile, name, 'accessible/source selection disagreement')
                reported_count = Atspi.Text.get_character_count(node)
                attrs, attr_start, attr_end = Atspi.Text.get_attribute_run(node, 0, False)
                head_attributes = (dict(attrs), attr_start, attr_end)
                if profile.startswith('stock'):
                    stock_head_attributes[name] = head_attributes
                word_ranges = []
                for position in sorted({0, 1, max(0, caret - 1), caret, len(observed) - 1, len(observed)}):
                    span = Atspi.Text.get_string_at_offset(node, position, Atspi.TextGranularity.WORD)
                    word_ranges.append({'offset': position, 'text': span.content,
                        'start': span.start_offset, 'end': span.end_offset,
                        'sourceMatches': 0 <= span.start_offset <= span.end_offset <= len(observed)
                            and span.content == observed[span.start_offset:span.end_offset]})
                if profile.startswith('stock'):
                    stock_word_ranges[name] = word_ranges
                rect = Atspi.Text.get_character_extents(node, caret, Atspi.CoordType.WINDOW)
                extents = [rect.x, rect.y, rect.width, rect.height]
                native_extents = state['characterWindowRect']
                hit = None
                if state['characterVisible'] and native_extents[2] > 1 and native_extents[3] > 1:
                    hit = Atspi.Text.get_offset_at_point(node, native_extents[0] + 1,
                        native_extents[1] + native_extents[3] // 2, Atspi.CoordType.WINDOW)
                query_matches = reported_count == len(observed) and head_attributes == stock_head_attributes[name]
                query_matches = query_matches and word_ranges == stock_word_ranges[name] and all(
                    span['sourceMatches'] for span in word_ranges)
                query_matches = query_matches and extents == native_extents and (hit is None or hit == caret)
                query = {'characterCount': reported_count, 'headAttributes': head_attributes, 'wordRanges': word_ranges,
                    'characterWindowRect': extents, 'nativeCharacterWindowRect': native_extents,
                    'hitTestQueried': hit is not None, 'hitOffset': hit, 'matches': query_matches}
                query_pass = query_matches and query_pass
                batch = events[begin:]
                changes = [e for e in batch if e.get('type', '').startswith('object:text-changed')]
                entry = {'action': name, 'events': batch, 'changes': changes, 'sourceState': state, 'accessibleCaret': caret, 'accessibleScalars': len(observed), 'directedSelectionScalars': selected, 'accessibleSelections': ranges, 'externalQueries': query}
                actions.append(entry)
                return changes
            begin = len(events)
            assert Atspi.Text.set_caret_offset(node, q), (profile, 'tail caret refused')
            until(lambda: Atspi.Text.get_caret_offset(node) == q, 'tail caret did not settle')
            remount = record('tail-remount', begin, source, q)
            profile_pass = not remount
            source_payload = '\r\n' if text_case == 'newline' and '\r\n' in source else payload
            expected = source[:raw] + source_payload + source[raw:]
            for key, name, after, caret, kind in [(input_key, 'insert', expected, q + 1, 'insert'), ('ctrl+z', 'undo', source, q, 'delete'), ('ctrl+shift+z', 'redo', expected, q + 1, 'insert')]:
                begin = len(events)
                subprocess.run(['xdotool', 'key', '--clearmodifiers', key], check=True)
                batch = record(name, begin, after, caret)
                correct = len(batch) == 1 and batch[0]['type'].endswith(':' + kind) and (batch[0]['detail1'] == q) and (batch[0]['detail2'] == 1) and (batch[0]['data'] == payload)
                actions[-1]['eventMatchesStockEdit'] = correct
                profile_pass = correct and profile_pass
            if text_case == 'astral':
                begin = len(events)
                subprocess.run(['xdotool', 'key', '--clearmodifiers', 'shift+Left'], check=True)
                selected_changes = record('select-astral', begin, expected, q, q + 1)
                profile_pass = not selected_changes and profile_pass
                replacement = '👝'
                replaced = source[:raw] + replacement + source[raw:]
                for key, name, after, changes_expected, caret in [
                    ('U1f45d', 'replace-astral', replaced, [('delete', payload), ('insert', replacement)], q + 1),
                    ('ctrl+z', 'undo-replacement', expected, [('delete', replacement), ('insert', payload)], None),
                    ('ctrl+shift+z', 'redo-replacement', replaced, [('delete', payload), ('insert', replacement)], None),
                ]:
                    begin = len(events)
                    subprocess.run(['xdotool', 'key', '--clearmodifiers', key], check=True)
                    batch = record(name, begin, after, caret)
                    actual = [(event['type'].rsplit(':', 1)[-1], event['data']) for event in batch]
                    correct = actual == changes_expected and all(event['detail1'] == q and event['detail2'] == 1 for event in batch)
                    actions[-1]['eventMatchesStockEdit'] = correct
                    profile_pass = correct and profile_pass
            profile_pass = query_pass and profile_pass
            results[profile] = {'pid': proc.pid, 'role': node.get_role_name(), 'targetScalar': q, 'textCase': text_case, 'payload': payload, 'actions': actions, 'matches': profile_pass}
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
    parser.add_argument('--text-case', choices=['ascii', 'astral', 'combining', 'newline'], default='ascii', help='single Unicode scalar keyboard input; astral also replaces a selected emoji, newline uses Return')
    parser.add_argument('--fixture', choices=['wide', 'lines'], default='wide', help='oversized paragraph or many short Unicode CRLF lines')
    parser.add_argument('--driver', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    binary, out = (args.binary.resolve(), args.directory.resolve())
    if args.driver:
        return drive(binary, out, args.text_case, args.fixture)
    if not args.xvfb:
        parser.error('Xvfb is unavailable; supply --xvfb PATH')
    if args.timeout <= 0:
        parser.error('--timeout must be positive')
    return run_private(binary, out, args.xvfb, args.timeout, args.text_case, args.fixture)
if __name__ == '__main__':
    raise SystemExit(main())
