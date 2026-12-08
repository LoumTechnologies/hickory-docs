<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Review genuine refactorings beside retained code

For maintainers verifying the TypeScript edits-only bridge through the simple editors.

Use an isolated installed TypeScript Language Server6.1.0 and TypeScript6.0.3.
The fixture requests extraction, accessor generation, unused-import cleanup and
movement into a new file; the engine asks for edits without executing an
application command. Each host opens the existing action menu and selects the
original action. Ordinary changes apply to drafts with coordinated Undo/Redo.
The new-file action instead requires explicit reviewed publication, and both
Undo and Redo require reviewing and publishing the inverse namespace change.
An earlier unsaved edit, editor identity, selection and geometry or native state
must survive. A CRLF source with a preceding supplementary Unicode character
checks authored UTF-16 selection and byte preservation on each host. Draft-only cases leave saved source unchanged; the resource inverse
restores the original saved source and removes the newly created destination.
Compile the resulting drafts separately with the same installed TypeScript.

These are actual provider and host paths, not a claim about every provider or
native physical input/accessibility. The driver checks the exact native test ran
without a skip. Install the two pinned tools only under `target/refactor-provider`.

Organize imports has its own command and request kind. TypeScript Language
Server 6.1.0 sorts and combines imports through this action. Its generic
cleanup offers Remove Unused Imports separately. The focused replay
compares the entire organized draft, including the emoji, unused import
and unsaved comment, before compiling it. The action creates no namespace
journal.

The Rust editor replay reads the mounted source field and its viewport. It
repeats the action after Undo and types into the same draft while the review
is open. The old review must refuse Apply and leave that newer draft intact.

The Android emulator replay opens the production Edit menu, enters the draft
through the mounted editor and checks the review, Apply and workspace history.
The host compares the editor's reported text and saved bytes and compiles the
actual organized draft. The Android review is modal, so this replay observes
caret position and editor bounds after dismissal.
The controller replay can advance the draft behind that modal review. It
checks stale-source refusal with the same genuine provider proposal.

Choose `apple --organize-imports-only --rust-editor` for the Rust-backed
macOS editor. A longer fixture gives this run a nonzero scroll position.
Before the change, verify that the mounted pane is the Rust-backed source
view. The same native field then receives the edit that retires the review.

## Keep the fixture and compiler outside the user's source

<ui:copy id="provider-refactor-host-driver">
#!/usr/bin/env python3
"""Genuine edits-only TypeScript refactoring through one simple host."""
import argparse,importlib.util,json,os,re,socket,subprocess,tempfile,time,xml.etree.ElementTree as ET
from contextlib import nullcontext
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
# The new-file refactoring is a namespace proposal. Its explicit Save and both
# reviewed inverse publications exercise source/draft separation, rather than
# treating a newly created file as an ordinary draft-only action.
CASES=[
 {'path': 'crlf-extract.ts', 'source': '// 😀 retained line endings\r\nfunction greetCR(name: string) { return "Hello " + name; }\r\nconsole.log(greetCR("Ada"));\r\n', 'selection': '"Hello " + name', 'title': "Extract to inner function in function 'greetCR'", 'expected': 'function newFunction'},
 {'path':'extract.ts','source':'function greet(name: string) { return "Hello " + name; }\nconsole.log(greet("Ada"));\n','selection':'"Hello " + name','title':"Extract to inner function in function 'greet'",'expected':'function newFunction'},
 {'path':'accessor.ts','source':'class Person { name = "Ada"; }\nconst person = new Person();\nconsole.log(person.name);\n','selection':'name','title':"Generate 'get' and 'set' accessors",'expected':'get name()'},
 {'path': 'move.ts', 'source': 'function relocate(name: string) { return "Hello " + name; }\nconsole.log(relocate("Ada"));\n', 'selection': 'function relocate(name: string) { return "Hello " + name; }', 'title': 'Move to a new file', 'expected': 'import { relocate }', 'resources': 'yes', 'created': 'relocate.ts'},
 {'path':'cleanup.ts','source':'import { unused, useful } from "./library";\nconsole.log(useful);\n','selection':'unused','title':'Remove Unused Imports','expected':'import { useful }','command':'symbol.sourceActions','menu':'Preview source cleanup and generation','prepare':'Prepare source actions'},
]
IMPORT_ORGANIZATION = {
 'path': 'organize.ts',
 'source': '// 😀 import order\nimport { zebra, unused, useful } from "./library";\nconsole.log(useful, zebra);\n',
 'selection': 'useful, zebra',
 'title': 'Organize Imports',
 'expected': 'import { unused, useful, zebra }',
 'command': 'symbol.organizeImports',
 'menu': 'Organize imports',
 'prepare': 'Prepare import organization',
}

def rust_import_organization(driver, root, artifacts):
 case=IMPORT_ORGANIZATION
 path=case['path']
 dirty='// retained dirty\n'
 draft=case['source']+dirty
 changed=draft.replace('{ zebra, unused, useful }', '{ unused, useful, zebra }')
 anchor=len(draft[:draft.index(case['selection'])].encode('utf-16-le'))//2
 head=anchor+len(case['selection'])

 def read(source, **kwargs):
  state=driver.act('rust-review-source',path=path,source=source,**kwargs)
  assert state['retained'], state
  assert (root/path).read_bytes()==case['source'].encode()
  return state

 def prepare():
  driver.act('change-open',command=case['menu'])
  deadline=time.monotonic()+30
  while case['title'] not in (reading:=driver.act('change-prepare',command=case['prepare'])):
   assert time.monotonic()<deadline, reading
   time.sleep(.05)
  driver.act('action-choose',title=case['title'])

 before=read(draft,url=driver.url,append=dirty,anchor=anchor,head=head)
 assert (before['anchor'],before['head'])==(anchor,head), before
 prepare()
 assert read(draft)==before
 driver.act('change-apply')
 assert 'Applied 1 source drafts' in driver.act('change-notice')
 driver.act('change-close')
 applied=read(changed)
 for command, source in [('Undo',draft),('Redo',changed),('Undo',draft)]:
  driver.act('change-open',command=f'{command} workspace change')
  assert f'Workspace {command.lower()} applied to 1 drafts' in driver.act('change-notice')
  driver.act('change-close')
  state=read(source)
  assert all(state[key]==before[key] for key in ('x','y','width','height')), state
 assert all(applied[key]==before[key] for key in ('x','y','width','height')), applied
 (artifacts/path).write_bytes(changed.encode())

 prepare()
 latest=read(draft+'// typed during review\n',append='// typed during review\n')
 driver.act('change-apply')
 assert 'changed' in driver.act('change-notice')
 driver.act('change-close')
 assert read(latest['source'])==latest

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('host',choices=['browser','apple','android','android-mounted'])
 parser.add_argument('--skip-build',action='store_true')
 parser.add_argument('--organize-imports-only',action='store_true')
 parser.add_argument('--browser-root',action='store_true')
 parser.add_argument('--rust-editor',action='store_true')
 args=parser.parse_args()
 if args.host=='android-mounted' and not args.organize_imports_only:
  parser.error('android-mounted requires --organize-imports-only')
 if args.rust_editor and (args.host=='android' or not args.organize_imports_only):
  parser.error('--rust-editor requires browser, apple or android-mounted with --organize-imports-only')
 cases=[IMPORT_ORGANIZATION] if args.organize_imports_only else CASES
 if args.host=='apple' and args.rust_editor:
  cases=[{**IMPORT_ORGANIZATION, 'source': IMPORT_ORGANIZATION['source']+'// viewport padding\n'*100}]
 tools=Path(os.environ.get('HICKORY_REFACTOR_TOOLS', ROOT/'target/refactor-provider/node_modules')).resolve()
 server=tools/'typescript-language-server/lib/cli.mjs';compiler=tools/'typescript/lib/tsc.js'
 for package,version in [('typescript-language-server','6.1.0'),('typescript','6.0.3')]:assert json.loads((tools/package/'package.json').read_text())['version']==version
 spec=importlib.util.spec_from_file_location('fixture',ROOT/'scripts/test-simple-browser.py');fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
 with tempfile.TemporaryDirectory(prefix='hickory-refactor-host-') as temporary:
  folder=Path(temporary).resolve();root=folder/'workspace';root.mkdir();artifacts=folder/'drafts';artifacts.mkdir();processes=[];driver=None
  for case in cases:(root/case['path']).write_text(case['source'])
  library='export const unused = 99;\nexport const useful = 41;\nexport const zebra = 42;\n';(root/'library.ts').write_text(library);(artifacts/'library.ts').write_text(library)
  (root/'.hickory-refactor-fixture').write_text('owned-refactor-v1\n');(root/'.hickory-refactor-cases.json').write_text(json.dumps(cases));(root/'package.json').write_text('{"type":"module"}');(root/'tsconfig.json').write_text('{"compilerOptions":{"strict":true,"target":"ES2022","ignoreDeprecations":"6.0"}}')
  (root/'node_modules').mkdir();(root/'node_modules/typescript').symlink_to(tools/'typescript',target_is_directory=True)
  (root/'.hick-lsp.json').write_text(json.dumps({'servers':{'typescript':{'command':['node',str(server),'--stdio']}}}))
  env={**os.environ,'HICKORY_STATE_DIR':str(folder/'state')}
  with socket.socket() as reservation:reservation.bind(('127.0.0.1',0));port=reservation.getsockname()[1]
  engine_path=os.environ.get('HICKORY_SIMPLE_TEST_ENGINE', str(ROOT/'target/source-edit-focus/debug/examples/engine_client'))
  browser_origin=[] if args.host=='android-mounted' else [f'http://127.0.0.1:{port}']
  engine=fixture.start([engine_path,str(root),'window',*browser_origin],env=env);processes.append(engine)
  try:
   origin=fixture.origin(engine)
   if args.host=='browser':
    config=['--config','vite.config.ts','--mode','test'] if args.browser_root and not args.rust_editor else ['--config','vite.simple.config.ts']
    entry='/' if args.browser_root else '/simple.html'
    vite=fixture.start(['node','node_modules/vite/bin/vite.js',*config,'--host','127.0.0.1','--port',str(port),'--strictPort'],cwd=ROOT/'apps/web',env={**env,'HICKORY_API_ORIGIN':origin});processes.append(vite);driver=fixture.BrowserDriver(fixture.origin(vite)+entry,navigate=not args.rust_editor)
    if args.rust_editor:
     rust_import_organization(driver,root,artifacts)
    for case in ([] if args.rust_editor else cases):
     path=case['path'];draft=case['source']+'// retained dirty\n';start=len(draft[:draft.index(case['selection'])].encode('utf-16-le'))//2;driver.act('open',path=path);driver.act('remember-editor',path=path);driver.act('construction-set-source',path=path,source=draft);position=driver.act('editor-position',path=path,anchor=start,head=start+len(case['selection'].encode('utf-16-le'))//2);size=driver.act('editor-size',path=path);driver.act('change-open',command=case.get('menu','Refactor and quick fixes'));deadline=time.monotonic()+30
     while case['title'] not in (reading:=driver.act('change-prepare',command=case.get('prepare','Prepare provider actions'))):
      assert time.monotonic()<deadline,reading;time.sleep(.05)
     driver.act('action-choose',title=case['title'],resources=bool(case.get('resources')));assert driver.act('construction-source',path=path)==draft;assert (root/path).read_bytes().decode('utf-8')==case['source'];assert not case.get('created') or not(root/case['created']).exists();assert driver.act('editor-position',path=path)==position;assert driver.act('editor-size',path=path)==size;driver.act('change-resource-save' if case.get('resources') else 'change-apply');driver.act('change-close');changed=driver.act('construction-source',path=path);assert case['expected'] in changed and '// retained dirty' in changed,changed;(artifacts/path).write_text(changed)
     driver.act('change-open',command='Undo workspace change');
     if case.get('resources'):driver.act('change-resource-ready');driver.act('change-resource-save')
     driver.act('change-close');assert driver.act('construction-source',path=path)==draft;
     if case.get('resources'):assert (root/path).read_bytes().decode('utf-8')==case['source'] and not(root/case['created']).exists()
     driver.act('change-open',command='Redo workspace change');
     if case.get('resources'):driver.act('change-resource-ready');driver.act('change-resource-save')
     driver.act('change-close');assert driver.act('construction-source',path=path)==changed;assert driver.act('editor-is-retained',path=path) and driver.act('editor-size',path=path)==size
     if case.get('created'):
      driver.act('open',path=case['created']);(artifacts/case['created']).write_text(driver.act('construction-source',path=case['created']))
   elif args.host=='android-mounted':
    spec=importlib.util.spec_from_file_location('source_completion', ROOT/'scripts/test-source-completion-browser.py')
    android=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(android)
    case=IMPORT_ORGANIZATION
    source=android.android_routed_acceptance(root, {}, None, lambda: nullcontext(origin),
      rust=args.rust_editor, organize_case=case)
    (artifacts/case['path']).write_text(source, encoding='utf-8')
   else:
    env.update(HICKORY_REFACTOR_ORIGIN=origin,HICKORY_REFACTOR_WORKSPACE=str(root),HICKORY_REFACTOR_ARTIFACTS=str(artifacts));name='testGenuineExtractAndGenerationKeepDirtyEditorAndHistory' if args.host=='apple' else 'genuineExtractAndGenerationKeepDirtyEditorAndHistory';report=folder/'native.xml'
    if args.host=='apple':
     env['HICKORY_RUST_EDITOR']=str(int(args.rust_editor))
     if args.rust_editor:
      name='testGenuineOrganizeImportsInRustEditor'
      command=['just','_apple-simple-swift','test','--jobs','2']
     else:
      command=['swift','test','--jobs','2','--package-path','apps/apple-simple','--scratch-path','target/apple-simple-appkit-spm']
     command+=['--filter','ProviderRefactorTests.'+name+'$','--xunit-output',str(report)]+(['--skip-build'] if args.skip_build else [])
    else:report=ROOT/'apps/android-simple/app/build/test-results/testDebugUnitTest/TEST-com.hickorydocs.simple.ProviderRefactorTest.xml';command=[str(ROOT/'target/simple-android-gradle'),'-Pandroid.builder.sdkDownload=false',':app:testDebugUnitTest','--tests','com.hickorydocs.simple.ProviderRefactorTest.'+name,'--rerun']
    report.unlink(missing_ok=True);log=ROOT/'target'/f'provider-refactor-{args.host}-actual.log'
    with log.open('w') as output:result=subprocess.run(command,cwd=ROOT,env=env,stdout=output,stderr=subprocess.STDOUT,timeout=600)
    assert result.returncode==0,str(log)
    if report.exists():
     rows=list(ET.parse(report).getroot().iter('testcase'));assert len(rows)==1 and rows[0].get('name','').split('(')[0]==name and not any(rows[0].find(key) is not None for key in ['failure','error','skipped']),str(report)
    else:assert args.host=='apple' and 'Executed 1 test, with 0 failures' in log.read_text() and re.search(re.escape(name)+r'.*passed',log.read_text()) and 'Test skipped' not in log.read_text()
   for case in cases:
    assert case.get('resources') or (root/case['path']).read_bytes().decode('utf-8')==case['source'];assert case['expected'] in (artifacts/case['path']).read_text()
    if case.get('created'):assert (root/case['created']).is_file() and (artifacts/case['created']).is_file()
   result=subprocess.run(['node',str(compiler),'--noEmit','--strict','--target','ES2022','--module','ESNext','--moduleResolution','bundler','--ignoreConfig',*[str(artifacts/name) for case in cases for name in [case['path']]+([case['created']] if case.get('created') else [])]],capture_output=True,text=True,timeout=60);assert result.returncode==0,result.stdout+result.stderr
   cache=root/'.hick-cache'
   if args.organize_imports_only:
    changed=(artifacts/IMPORT_ORGANIZATION['path']).read_bytes()
    expected=cases[0]['source'].replace('{ zebra, unused, useful }', '{ unused, useful, zebra }')+'// retained dirty\n'
    assert changed==expected.encode(), changed
    assert not (cache/'resource-changes').exists()
    print(f'PASS {args.host}: genuine Organize imports preserved the dirty draft and saved bytes through review, Apply, Undo and Redo. TypeScript accepted the exact resulting draft.')
   else:
    assert {child.name for child in cache.iterdir()}=={'resource-changes'}
    records=list((cache/'resource-changes').iterdir())
    assert len(records)==3*sum(bool(case.get('resources')) for case in cases)
    assert all(record.is_dir() and not record.is_symlink() and (record/'manifest.json').is_file() for record in records)
    print('PASS '+args.host+': genuine extraction, generation, cleanup and move to a new file; guarded resource publication and inverse/redo; retained dirty editor/history and TypeScript-checked resulting drafts; physical input/accessibility remains unverified.')
  finally:
   if driver:driver.close()
   for process in reversed(processes):fixture.stop(process)
if __name__=='__main__':main()
</ui:copy>
<ui:file path="scripts/test-provider-refactor-host.py"><ui:paste select="#provider-refactor-host-driver"/></ui:file>

## Exercise the mounted AppKit editor through the existing action menu

For a resource change that replaces the selected declaration, the fixture may
name the exact replacement text in `selection_after`. Check the UTF-16 range
on the mounted NSTextView and its buffer after review, Save, Undo and Redo.
This follows the selected source through the whole publication cycle.

<ui:copy id="provider-refactor-apple-actual">
import XCTest
import SwiftUI
#if os(macOS)
import AppKit
#endif
@testable import HickorySimple
@MainActor final class ProviderRefactorTests:XCTestCase {
 #if os(macOS)
 func testGenuineExtractAndGenerationKeepDirtyEditorAndHistory()async throws {
  try await replayProviderEdits(rust: false)
 }

 func testGenuineOrganizeImportsInRustEditor()async throws {
  try await replayProviderEdits(rust: true)
 }

 private func replayProviderEdits(rust: Bool) async throws {
  let env=ProcessInfo.processInfo.environment
  guard let origin=env["HICKORY_REFACTOR_ORIGIN"],let root=env["HICKORY_REFACTOR_WORKSPACE"],let artifacts=env["HICKORY_REFACTOR_ARTIFACTS"] else{throw XCTSkip("Use the owned provider-refactor host fixture.")}
  let directory=URL(fileURLWithPath:root);guard try String(contentsOf:directory.appendingPathComponent(".hickory-refactor-fixture"),encoding:.utf8)=="owned-refactor-v1\n" else{throw EngineError(message:"Owned refactor fixture required.")}
  let cases=try XCTUnwrap(JSONSerialization.jsonObject(with:Data(contentsOf:directory.appendingPathComponent(".hickory-refactor-cases.json"))) as? [[String:String]])
  _=NSApplication.shared;NSApp.setActivationPolicy(.regular);let engine=try Engine(address:origin),w=Workspace();w.engine=engine;let listing=try await engine.files();w.rootFiles=listing.tree;w.sourceRootAddress=listing.root_path;w.sourceWorkspaceID=listing.workspace_id
  let host=NSHostingView(rootView:WorkspaceView(workspace:w)),window=NSWindow(contentRect:NSRect(x:0,y:0,width:980,height:700),styleMask:[.titled],backing:.buffered,defer:false);window.contentView=host;window.makeKeyAndOrderFront(nil)
  defer{for b in w.buffers.values{b.language?.close()};w.sourceTestIndex?.stop();window.orderOut(nil);window.contentView=nil}
  func settle(_ message:String,_ test:()->Bool)async throws{for _ in 0..<600{if test(){return};try await Task.sleep(for:.milliseconds(20))};throw EngineError(message:message)}
  func native(_ view:NSView)->NSTextView?{if let text=view as? NSTextView{return text};return view.subviews.lazy.compactMap{native($0)}.first}
  for item in cases {
   let path=try XCTUnwrap(item["path"]),source=try XCTUnwrap(item["source"]),selected=try XCTUnwrap(item["selection"]),title=try XCTUnwrap(item["title"]),expected=try XCTUnwrap(item["expected"]);let file=try XCTUnwrap(w.rootFiles.first{$0.path==path}),b=try await w.loadBuffer(file);w.showSource(path);host.layoutSubtreeIfNeeded();try await settle("Code editor did not mount"){b.sourceEditorState?()?.attached==true};let editor=try XCTUnwrap(native(host)),identity=try XCTUnwrap(b.sourceEditorState?()).identity,scroll=try XCTUnwrap(editor.enclosingScrollView),geometry=scroll.convert(scroll.bounds,to:host)
   editor.setSelectedRange(NSRange(location:editor.string.utf16.count,length:0));editor.insertText("// retained dirty\n",replacementRange:editor.selectedRange());let draft=b.text;XCTAssertEqual(draft,source+"// retained dirty\n");editor.setSelectedRange((draft as NSString).range(of:selected));let selection=b.selection
   let document = directory.appendingPathComponent(path)
   var scrolled: NSPoint?
   if rust {
    #if canImport(HickoryRustEditor)
    XCTAssertTrue(b.rustEditor?.surface.editor === editor)
    #else
    XCTFail("Build the Rust-backed macOS editor for this mounted replay")
    #endif
    XCTAssertEqual(path, "organize.ts")
    XCTAssertEqual(selection, NSRange(location: 82, length: 13))
    scroll.contentView.scroll(to: NSPoint(x: 0, y: 20))
    scroll.reflectScrolledClipView(scroll.contentView)
    scrolled = scroll.contentView.bounds.origin
    XCTAssertGreaterThan(scrolled?.y ?? 0, 0)
   }
   func checkImportDraft(_ content: String, _ selected: NSRange, _ viewport: NSPoint?) throws {
    guard rust else { return }
    XCTAssertTrue(exactUTF8(b.text, content))
    XCTAssertTrue(exactUTF8(editor.string, content))
    XCTAssertTrue(native(host) === editor)
    XCTAssertEqual(b.sourceEditorState?()?.identity, identity)
    XCTAssertEqual(editor.selectedRange(), selected)
    XCTAssertEqual(b.selection, selected)
    if let viewport {
     XCTAssertEqual(scroll.contentView.bounds.origin.x, viewport.x, accuracy: 1)
     XCTAssertEqual(scroll.contentView.bounds.origin.y, viewport.y, accuracy: 1)
    }
    XCTAssertEqual(try Data(contentsOf: document), Data(source.utf8))
   }
   let selectionAfter = item["selection_after"]
   func checkSelection(_ expectedText: String, after operation: String) {
    guard selectionAfter != nil else { return }
    let range = (b.text as NSString).range(of: expectedText)
    XCTAssertNotEqual(range.location, NSNotFound, operation)
    XCTAssertTrue(w.currentBuffer === b, operation)
    XCTAssertEqual(editor.selectedRange(), range, operation)
    XCTAssertEqual(b.selection, range, operation)
    XCTAssertEqual(b.sourceEditorState?()?.identity, identity, operation)
    print("HickoryAppKitRefactorSelection \(operation) \(range.location) \(range.length)")
   }
   try XCTUnwrap(w.commands().first{$0.id==(item["command"] ?? "symbol.actions")}).run();for _ in 0..<200{await w.changes.prepare(w);if w.changes.choices.contains(where:{$0["title"] as? String==title}){break};try await Task.sleep(for:.milliseconds(50))};let index=try XCTUnwrap(w.changes.choices.firstIndex{$0["title"] as? String==title});await w.changes.choose(index,workspace:w);if item["resources"] != nil {XCTAssertNotNil(w.resourceRestoration.review,w.resourceRestoration.notice)}else{XCTAssertNotNil(w.changes.plan,w.changes.notice)};XCTAssertEqual(b.text,draft);XCTAssertEqual(b.selection,selection);XCTAssertEqual(try String(contentsOf:directory.appendingPathComponent(path),encoding:.utf8),source);if let created=item["created"] {XCTAssertFalse(FileManager.default.fileExists(atPath:directory.appendingPathComponent(created).path))};try await Task.sleep(for:.milliseconds(50));host.layoutSubtreeIfNeeded();XCTAssertEqual(scroll.convert(scroll.bounds,to:host),geometry)
   checkSelection(selected, after: "Review")
   try checkImportDraft(draft, selection, scrolled)
   if item["resources"] != nil {await w.resourceRestoration.publish(w);XCTAssertNotNil(w.resourceRestoration.lastRecovery,w.resourceRestoration.notice)}else{w.changes.apply(w)}
   let changed=b.text;XCTAssertTrue(changed.contains(expected),w.changes.notice);XCTAssertTrue(changed.contains("// retained dirty"));try changed.write(to:URL(fileURLWithPath:artifacts).appendingPathComponent(path),atomically:true,encoding:.utf8)
   try checkImportDraft(draft.replacingOccurrences(of: "{ zebra, unused, useful }", with: "{ unused, useful, zebra }"), selection, scrolled)
   if let selectionAfter { checkSelection(selectionAfter, after: "Save") }
   w.changes.open("undo",workspace:w);if item["resources"] != nil {try await settle("Inverse resource review unavailable"){w.resourceRestoration.review != nil};await w.resourceRestoration.publish(w)};XCTAssertEqual(b.text,draft);if let created=item["created"] {XCTAssertFalse(FileManager.default.fileExists(atPath:directory.appendingPathComponent(created).path));XCTAssertEqual(try String(contentsOf:directory.appendingPathComponent(path),encoding:.utf8),source)}
   checkSelection(selected, after: "Undo")
   try checkImportDraft(draft, selection, scrolled)
   w.changes.open("redo",workspace:w);if item["resources"] != nil {try await settle("Redo resource review unavailable"){w.resourceRestoration.review != nil};await w.resourceRestoration.publish(w)};XCTAssertEqual(b.text,changed)
   if let selectionAfter { checkSelection(selectionAfter, after: "Redo") }
   try checkImportDraft(changed, selection, scrolled)
   if rust {
    w.changes.open("undo", workspace: w)
    try checkImportDraft(draft, selection, scrolled)
    try XCTUnwrap(w.commands().first { $0.id == "symbol.organizeImports" }).run()
    for _ in 0..<200 {
     await w.changes.prepare(w)
     if w.changes.choices.contains(where: { $0["title"] as? String == title }) { break }
     try await Task.sleep(for: .milliseconds(50))
    }
    let choice = try XCTUnwrap(w.changes.choices.firstIndex { $0["title"] as? String == title }, w.changes.notice)
    await w.changes.choose(choice, workspace: w)
    XCTAssertNotNil(w.changes.plan, w.changes.notice)
    editor.setSelectedRange(NSRange(location: editor.string.utf16.count, length: 0))
    editor.insertText("!", replacementRange: editor.selectedRange())
    let newer = draft + "!"
    let newerSelection = NSRange(location: newer.utf16.count, length: 0)
    let newerViewport = scroll.contentView.bounds.origin
    try checkImportDraft(newer, newerSelection, newerViewport)
    w.changes.apply(w)
    XCTAssertTrue(w.changes.notice.contains("changed. Prepare again."), w.changes.notice)
    try checkImportDraft(newer, newerSelection, newerViewport)
   }
   w.changes.close(w);XCTAssertEqual(b.sourceEditorState?()?.identity,identity);XCTAssertEqual(scroll.convert(scroll.bounds,to:host),geometry);if item["resources"] == nil {XCTAssertEqual(try String(contentsOf:directory.appendingPathComponent(path),encoding:.utf8),source)};if let created=item["created"] {let next=try XCTUnwrap(w.buffers[created]);try next.text.write(to:URL(fileURLWithPath:artifacts).appendingPathComponent(created),atomically:true,encoding:.utf8)}
  }
 }
 #endif
}
</ui:copy>
<ui:file path="apps/apple-simple/Tests/ProviderRefactorTests.swift"><ui:paste select="#provider-refactor-apple-actual"/></ui:file>

## Exercise the Compose state and integrated production controller

<ui:copy id="provider-refactor-android-actual">
package com.hickorydocs.simple
import org.junit.Test
import org.junit.Assert.*
import kotlinx.coroutines.*
import androidx.compose.ui.text.TextRange
import org.json.JSONArray
class ProviderRefactorTest {
 @Test fun genuineExtractAndGenerationKeepDirtyEditorAndHistory()=runBlocking {
  val origin=System.getenv("HICKORY_REFACTOR_ORIGIN");org.junit.Assume.assumeNotNull(origin);val root=java.io.File(System.getenv("HICKORY_REFACTOR_WORKSPACE")?:error("Owned fixture required"));check(java.io.File(root,".hickory-refactor-fixture").readText()=="owned-refactor-v1\n");val artifacts=java.io.File(System.getenv("HICKORY_REFACTOR_ARTIFACTS")?:error("Owned artifacts required"));val cases=JSONArray(java.io.File(root,".hickory-refactor-cases.json").readText());val scope=CoroutineScope(SupervisorJob()+Dispatchers.Default);val w=Workspace(scope);val engine=Engine(origin!!);w.engine=engine;val (_,tree)=engine.files();w.rootFiles=tree
  try{for(i in 0 until cases.length()){
   val item=cases.getJSONObject(i);val path=item.getString("path");val source=item.getString("source");val selected=item.getString("selection");val title=item.getString("title");val b=w.loadBuffer(tree.first{it.path==path});w.show(path);val state=b.state;val scroll=b.sourceScroll;b.state.edit{replace(length,length,"// retained dirty\n")};b.advanceSourceRevision();val draft=b.text;assertEquals(source+"// retained dirty\n",draft);val start=draft.indexOf(selected);b.state.edit{selection=TextRange(start,start+selected.length)};val selection=b.state.selection
   val descriptors=commandDescriptors(javaClass.classLoader!!.getResourceAsStream("commands.json")!!.bufferedReader().use{it.readText()});val command=w.commands(descriptors).first{it.id==item.optString("command","symbol.actions")};assertNull(command.reason);command.run();withTimeout(30000){while(w.changes.choices.none{it.optString("title")==title}){w.changes.prepare(w);if(w.changes.choices.none{it.optString("title")==title})delay(50)}};w.changes.choose(w.changes.choices.indexOfFirst{it.optString("title")==title},w);if(item.has("resources"))assertNotNull(w.resourceChanges.notice,w.resourceChanges.review)else assertNotNull(w.changes.notice,w.changes.plan);assertEquals(draft,b.text);assertEquals(selection,b.state.selection);assertEquals(source,java.io.File(root,path).readText());if(item.has("created"))assertFalse(java.io.File(root,item.getString("created")).exists());if(item.has("resources"))w.resourceChanges.apply(w)else w.changes.apply(w);val changed=b.text;assertTrue(w.changes.notice,changed.contains(item.getString("expected")));assertTrue(changed.contains("// retained dirty"));java.io.File(artifacts,path).writeText(changed);w.changes.open("undo",w);if(item.has("resources")){withTimeout(30000){while(w.resourceChanges.review==null)delay(20)};w.resourceChanges.apply(w)};assertEquals(draft,b.text);if(item.has("created")){assertFalse(java.io.File(root,item.getString("created")).exists());assertEquals(source,java.io.File(root,path).readText())};w.changes.open("redo",w);if(item.has("resources")){withTimeout(30000){while(w.resourceChanges.review==null)delay(20)};w.resourceChanges.apply(w)};assertEquals(changed,b.text);w.changes.close(w);assertSame(state,b.state);assertSame(scroll,b.sourceScroll);if(!item.has("resources"))assertEquals(source,java.io.File(root,path).readText());if(item.has("created")){val created=item.getString("created");java.io.File(artifacts,created).writeText(w.buffers[created]?.text?:error("Created editor missing"))}
   if (item.optString("command") == "symbol.organizeImports") {
    w.changes.open("undo", w)
    assertEquals(draft, b.text)
    command.run()
    withTimeout(30000) {
     while(w.changes.choices.none { it.optString("title") == title }) {
      w.changes.prepare(w)
      if(w.changes.choices.none { it.optString("title") == title }) delay(50)
     }
    }
    w.changes.choose(w.changes.choices.indexOfFirst { it.optString("title") == title }, w)
    assertNotNull(w.changes.notice, w.changes.plan)
    b.state.edit { replace(length, length, "!") }
    b.advanceSourceRevision()
    w.changes.apply(w)
    assertTrue(w.changes.notice, w.changes.notice.contains("changed. Prepare again."))
    assertEquals(draft + "!", b.text)
    assertSame(state, b.state)
    assertSame(scroll, b.sourceScroll)
    assertArrayEquals(source.toByteArray(Charsets.UTF_8), java.io.File(root, path).readBytes())
    w.changes.close(w)
   }
  }}finally{w.buffers.values.forEach{it.language?.close()};scope.cancel()}
 }
}
</ui:copy>
<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/ProviderRefactorTest.kt"><ui:paste select="#provider-refactor-android-actual"/></ui:file>
</ui:doc>
