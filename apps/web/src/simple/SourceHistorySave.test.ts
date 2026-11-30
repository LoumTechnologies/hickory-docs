import {afterEach,beforeAll,expect,it,vi} from 'vitest';
import {Buffer,Buffers} from './buffers';
import {historySourceHash} from './SourceHistory';
beforeAll(async()=>{const name='node:'+'crypto';const {webcrypto}=await import(name);Object.defineProperty(globalThis,'crypto',{value:webcrypto,configurable:true});});
afterEach(()=>vi.unstubAllGlobals());
function buffer(doc=false){const value=new Buffer({path:'literal %?#.py',name:'literal %?#.py',dir:false,...(doc?{doc_id:'doc-id'}:{})},'saved','old-hash',()=>{},false,'/workspace');value.saveGuard='loaded-physical-token';value.edit('submitted 😀');return value;}
async function reply(body:Record<string,unknown>,path:string){return {version:1,history_protocol:1,request_id:body.request_id,path,source_hash:await historySourceHash(String(body.source??body.content)),save_guard:'new-physical-token',hash:'new-hash',history:{available:true,outcome:'published'}};}
it('uses strict routes and advances only the exactly confirmed submitted baseline',async()=>{for(const doc of [false,true]){const value=buffer(doc),calls:{path:string;body:Record<string,unknown>}[]=[];vi.stubGlobal('fetch',vi.fn(async(path:string,init:RequestInit)=>{const body=JSON.parse(String(init.body));calls.push({path,body});value.edit('later unsaved');return new Response(JSON.stringify(await reply(body,value.file.path)));}));await value.save();expect(calls[0].path).toBe(doc?'/api/source-history/docs/doc-id':'/api/source-history/file');expect(calls[0].body.save_guard).toBe('loaded-physical-token');expect(value.base).toBe('submitted 😀');expect(value.text).toBe('later unsaved');expect(value.saveGuard).toBe('new-physical-token');expect(value.error).toBe('');}});
it('retains the exact consumed request after a lost reply without legacy fallback',async()=>{const value=buffer(),bodies:string[]=[],paths:string[]=[];let lost=true;vi.stubGlobal('fetch',vi.fn(async(path:string,init:RequestInit)=>{paths.push(path);bodies.push(String(init.body));if(lost){lost=false;throw Error('lost reply');}return new Response(JSON.stringify(await reply(JSON.parse(String(init.body)),value.file.path)));}));await value.save();expect(value.base).toBe('saved');expect(value.saveGuard).toBe('loaded-physical-token');await value.save();expect(bodies[0]).toBe(bodies[1]);expect(paths).toEqual(['/api/source-history/file','/api/source-history/file']);expect(value.base).toBe('submitted 😀');});
it('refuses absent baseline guards, unsupported routes and forged outcome echoes',async()=>{for(const mode of ['missing','404','version','history_protocol','path','request_id','source_hash','save_guard','history']){const value=buffer();if(mode==='missing')value.saveGuard=undefined;let calls=0;vi.stubGlobal('fetch',vi.fn(async(_path:string,init:RequestInit)=>{calls++;if(mode==='404')return new Response(JSON.stringify({error:'unavailable'}),{status:404});const result=await reply(JSON.parse(String(init.body)),value.file.path);(result as Record<string,unknown>)[mode]=mode==='save_guard'?'':mode==='history'?{available:true,outcome:'unknown'}:'foreign';return new Response(JSON.stringify(result));}));await value.save();expect(value.base).toBe('saved');expect(value.text).toBe('submitted 😀');expect(value.saveGuard).toBe(mode==='missing'?undefined:'loaded-physical-token');expect(value.error).not.toBe('');expect(calls).toBe(mode==='missing'?0:1);}});
it('refuses adopting a receipt after source identity or baseline changed',async()=>{for(const mode of ['file','namespace','guard','base','deleted']){const value=buffer();vi.stubGlobal('fetch',vi.fn(async(_path:string,init:RequestInit)=>{const result=await reply(JSON.parse(String(init.body)),value.file.path);if(mode==='file')value.file={...value.file};if(mode==='namespace')value.namespace='/replacement';if(mode==='guard')value.saveGuard='replacement';if(mode==='base')value.base='foreign baseline';if(mode==='deleted')value.resourceDeleted=true;return new Response(JSON.stringify(result));}));await value.save();expect(value.base).toBe(mode==='base'?'foreign baseline':'saved');expect(value.error).toContain('not confirmed');}});
it('keeps history availability distinct from a confirmed source save',async()=>{const value=buffer();vi.stubGlobal('fetch',vi.fn(async(_path:string,init:RequestInit)=>{const result=await reply(JSON.parse(String(init.body)),value.file.path);result.history={available:false,outcome:'published'};return new Response(JSON.stringify(result));}));await value.save();expect(value.base).toBe('submitted 😀');expect(value.error).toContain('Saved; local history is unavailable');});
it('retains source guards only from the original saved read',async()=>{vi.stubGlobal('fetch',vi.fn(async()=>new Response(JSON.stringify({path:'a.py',language:'python',content:'read source',hash:'hash',save_guard:'read-token'}))));const values=new Buffers(()=>{});values.workspace='/workspace';const value=await values.open({path:'a.py',name:'a.py',dir:false});expect(value.saveGuard).toBe('read-token');expect(value.base).toBe('read source');});
it('reads guarded raw UTF-8 with exact BOM and refuses malformed bytes', async () => {
  const content = '\ufeffCafe\u0301 🐝\r\n\0';
  const source = new TextEncoder().encode(content);
  const metadata = btoa(JSON.stringify({ path: 'large.md', save_guard: 'physical' })).replace(/=+$/, '');
  const load = async (body: Uint8Array<ArrayBuffer>) => {
    vi.stubGlobal('fetch', vi.fn(async (path: string, init: RequestInit) => {
      expect(path).toBe('/api/docs/doc');
      expect(new Headers(init.headers).get('Accept')).toBe('application/vnd.hickory.source+utf8');
      return new Response(body, { headers: {
        'content-type': 'application/vnd.hickory.source+utf8', 'content-length': String(body.byteLength),
        'x-hickory-source-metadata': metadata,
      } });
    }));
    return new Buffers(() => {}).open({ path: 'large.md', name: 'large.md', dir: false, doc_id: 'doc' });
  };
  const opened = await load(source);
  expect(opened.text).toBe(content);
  expect(opened.saveGuard).toBe('physical');
  await expect(load(new Uint8Array([0xff]))).rejects.toThrow();
});

it('replays the same large document upload with intact Unicode and both baselines', async () => {
  const value = buffer(true);
  const submitted = 'x'.repeat(16 * 1024 - 1) + '🐝\r\n\\"\0' + 'y'.repeat(1024 * 1024);
  const baseline = '\ufeff' + 'z'.repeat(1024 * 1024) + '\r\n';
  value.base = baseline;
  value.edit(submitted);
  const bodies: string[] = [];
  vi.stubGlobal('fetch', vi.fn(async (path: string, init: RequestInit) => {
    expect(path).toBe('/api/source-history/docs/doc-id');
    expect(new Headers(init.headers).get('Accept')).toBe('application/vnd.hickory.source-save+json');
    expect(init.body).toBeInstanceOf(Blob);
    bodies.push(await new Promise<string>((resolve, reject) => {
      const reader = new FileReader();
      reader.onload = () => resolve(String(reader.result));
      reader.onerror = () => reject(reader.error);
      reader.readAsText(init.body as Blob);
    }));
    if (bodies.length === 1) throw Error('reply lost');
    const body = JSON.parse(bodies[1]);
    expect(body.expected).toEqual({ source: baseline, disk: baseline });
    expect(body.source).toBe(submitted);
    return new Response(JSON.stringify(await reply(body, value.file.path)));
  }));
  await value.save();
  expect(value.base).toBe(baseline);
  await value.save();
  expect(value.error).toBe('');
  expect(value.base).toBe(submitted);
  expect(bodies[0]).toBe(bodies[1]);
});
