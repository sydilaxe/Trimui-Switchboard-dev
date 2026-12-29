"""Korg scenes in the editor, with a pretend nanoKONTROL Studio and nanoKEY Studio. python3 tests/korg_test.py [Korg scene files ...]"""
import asyncio,os,glob,sys
from playwright.async_api import async_playwright
def nktrl():
    d=bytearray(b'\xff'*560);d[:13]=b'Mix one\0\0\0\0\0\x01'
    for i in range(60):d[16+8*i:22+8*i]=bytes([i if i<16 else 16,0,20+i,0,127,0])
    d[0x200:0x209]=bytes([0,2,1,85,83,84,86,0,127]);return bytes(d)
def nkey():
    d=bytearray(b'\xff'*240);d[:12]=b'Keys\0\0\0\0\0\0\0\0';d[0x10]=16;d[0x60]=16
    for i in range(8):d[0x20+8*i:0x27+8*i]=bytes([1,0,46+i,128,128,128,0]);d[0x68+8*i:0x6d+8*i]=bytes([1,0,20+i,0,127])
    d[0xa8:0xb7]=bytes([1,1,18,0,127,0,18,0,127,0,17,0,127,255,255]);d[0xb8:0xbc]=bytes([1,1,0,127]);d[0xc0:0xc5]=bytes([0,1,19,0,127]);d[0xc8:0xce]=bytes([1,0,64,0,127,0]);return bytes(d)
def wrap(tag,scenes):
    n=len(scenes[0]);h=lambda t,z,c:tag+t+bytes([32,0,z&255,z>>8]+[0]*6+[255,255,c,0,0,0,n&255,n>>8,0,0]+[255]*4)
    return h(b'ScnS',len(scenes)*(n+32),len(scenes))+b''.join(h(b'ScnD',n,1)+s for s in scenes)
UNIT='''([id,sc])=>{window.unit=Array.from({length:8},()=>[...sc]);window.buf=[...sc];window.sent=[];window.quiet=false;window.refuse=false;midi.outputs.get('o').send=b=>{b=[...b];sent.push(b);if(quiet||b[5]!==id)return;
 const n=b.length-10;if((b[6]|b[7]<<7|b[8]<<14)!==n)throw Error('wrong length in the message');if(b.slice(1,-1).some(x=>x>127))throw Error('a byte over 127');
 const say=(...x)=>setTimeout(()=>ip.onmidimessage({data:Uint8Array.from([0xf0,0x42,0x40,0,1,id,x.length&127,x.length>>7,0,...x,0xf7])}),2);
 if(b[9]===0x14){buf=[...unit[b[10]]];say(0x4f,b[10]);say(0x23)}if(b[9]===0x10){const o=[0x40];for(let i=0;i<buf.length;i+=7){let h=0,g=[];for(let j=0;j<7&&i+j<buf.length;j++){if(buf[i+j]>127)h|=1<<j;g.push(buf[i+j]%128)}o.push(h,...g)}say(...o)}
 if(b[9]===0x40){if(refuse)return say(0x24);buf=[];for(let i=10;i<b.length-1;i+=8)for(let j=1;j<8&&i+j<b.length-1;j++)buf.push(b[i+j]+(b[i]>>(j-1)&1)*128);say(0x23)}if(b[9]===0x11){unit[b[10]]=[...buf];say(0x21)}}}'''
async def main():
  async with async_playwright() as p:
    b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox']);pg=await b.new_page(viewport={'width':1360,'height':820});er=[];pg.on('pageerror',lambda e:er.append(str(e)));asked=[];answer=['']
    async def dlg(d):asked.append(d.message);await d.accept(answer[0] if d.type=='prompt' else None)
    pg.on('dialog',lambda d:asyncio.ensure_future(dlg(d)))
    await pg.route('https://sw.test/*',lambda r:r.fulfill(path=os.path.abspath('editor/Switchboard Editor.html'),content_type='text/html'));await pg.goto('https://sw.test/')
    bad=0
    def ok(w,k,x=''):
      nonlocal bad;print('ok  ' if k else 'FAIL',w,'' if k else x);bad+=not k
    await pg.evaluate('''async pr=>{const ip=window.ip={id:'i',name:'In'},op={id:'o',name:'Out',send(){}};navigator.requestMIDIAccess=async()=>({inputs:new Map([['i',ip]]),outputs:new Map([['o',op]])});root=await navigator.storage.getDirectory();for(const n in pr)await write(await dir('profiles'),n,pr[n]);await openRoot(root)}''',{os.path.basename(x):open(x).read() for x in glob.glob('profiles/*.txt')})
    ok('every definition opens',await pg.evaluate('defs.every(d=>!d.err.length)'));await pg.click('#midi')
    for name,id,sc,tag,ext,row,at in(('nanoKONTROL Studio',0x37,nktrl(),b'1482','nktrl_st','Mute 3',0xe0),('nanoKEY Studio',0x36,nkey(),b'1480','nanokey_st','Pad 3',0x30)):
      print('--',name);say=lambda:pg.inner_text('#say');sl=str(list(sc)).replace(' ','');n=5 if id==0x37 else 8
      await pg.locator('#devs').get_by_role('button',name=name).click();await pg.select_option('#out','o');await pg.select_option('#in','i');await pg.evaluate(UNIT,[id,list(sc)])
      open(f'/tmp/one.{ext}_data','wb').write(wrap(tag,[sc])[32:]);open(f'/tmp/all.{ext}_set','wb').write(wrap(tag,[sc]*n))
      await pg.set_input_files('#file',[f'/tmp/one.{ext}_data',f'/tmp/all.{ext}_set']);await pg.wait_for_function(f"pats.filter(p=>p.dev==='{name}').length==={n+1}",timeout=5000)
      got=await pg.evaluate("async n=>{const o=[];for(const p of pats.filter(p=>p.dev===n))o.push([...kUnpack([...new Uint8Array(await(await p.h.getFile()).arrayBuffer())])]);return o}",name);ok(f"Korg's own files import: one scene, and a set of {n}",got==[list(sc)]*(n+1))
      await pg.click('#scene');await pg.click('#ksread');await pg.wait_for_selector('#ksstore');ok('a scene read, byte for byte',await pg.evaluate('JSON.stringify([...scene])')==sl)
      f=pg.get_by_label(row+' number',exact=True);await f.fill('77');await f.press('Tab');await pg.get_by_label('Knob 1 channel',exact=True).select_option(label='10')
      f=pg.get_by_label('Knob 2 number',exact=True);await f.fill('300');await f.press('Tab');k=0x10 if id==0x37 else 0x68;want=[[k,9],[at+2,77]]
      await pg.click('#kstry');await pg.wait_for_function("$('say').textContent.includes('Not stored')");ok('tried out only: no stored scene changed',await pg.evaluate(f'unit.every(u=>JSON.stringify(u)==="{sl}")'))
      asked.clear();await pg.get_by_label('Scene in the unit').select_option('2');await pg.click('#ksstore');await pg.wait_for_function("$('say').textContent.startsWith('Stored')")
      d=await pg.evaluate('sc=>unit.map(u=>u.map((x,i)=>x===sc[i]?null:[i,x]).filter(Boolean))',list(sc));ok('stored: scene 3 has the two changes, a number over 127 was refused, the rest is untouched',sorted(d[2])==sorted(want) and not any(d[:2]+d[3:]),str(d))
      ok('and it asked first',any('Replace scene 3' in a for a in asked),str(asked))
      await pg.evaluate(f"ip.onmidimessage({{data:Uint8Array.from([0xb9,{sc[k+2]},64])}})");ok('moving a control finds its row',await pg.evaluate("[...document.querySelectorAll('tr.hit td:first-child')].map(x=>x.textContent).includes('Knob 1')"))
      if id==0x36:
        f=pg.get_by_label('Pad 1 note 2',exact=True);await f.fill('60');await f.press('Tab');a=await pg.evaluate('scene[0x23]');await f.fill('');await f.press('Tab');ok("a pad's second note set, then none",a==60 and await pg.evaluate('scene[0x23]')==128)
      await pg.evaluate('refuse=true');await pg.click('#ksstore');await pg.wait_for_function("$('say').textContent.includes('refused')");ok('a refusal is said, and nothing stored after it',await pg.evaluate('sent.at(-1)[9]')==0x40);await pg.evaluate('refuse=false')
      await pg.evaluate('quiet=true');await pg.click('#kstry');await pg.wait_for_function("$('say').textContent.includes('did not answer')",timeout=5000);ok('silence is said',True);await pg.evaluate('quiet=false')
      answer[0]='Changed';await pg.click('#kssave');await pg.wait_for_function("pats.some(p=>p.file==='Changed.syx')");mine=await pg.evaluate('JSON.stringify([...scene])');await pg.screenshot(path=f'/tmp/shots/korg_{id:x}.png')
      r=pg.locator('.pt',has_text='Changed');await r.hover();await r.get_by_role('button',name='Edit',exact=True).click();await pg.wait_for_timeout(300);ok('saved, and opened again the same',await pg.evaluate('JSON.stringify([...scene])')==mine)
      await pg.click('#scene');await pg.evaluate("async()=>{for(const p of pats)await(await dir(p.top,p.dev)).removeEntry(p.file);await scan()}")
    for f in sys.argv[1:]:
      r=await pg.evaluate('b=>{const q=korgFile(Uint8Array.from(b));return q&&{n:q.name,c:q.scenes.length,s:kName(q.scenes[0]),same:q.scenes.every(d=>{const m=kPack(q.k,d);return kIs(q.k,m)&&kUnpack(m).every((x,i)=>x===d[i])})}}',list(open(f,'rb').read()));ok(f'{os.path.basename(f)}: {r}',bool(r and r['same']))
    ok('no page errors',not er,str(er));await b.close();return bad
raise SystemExit(asyncio.run(main()))
