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
