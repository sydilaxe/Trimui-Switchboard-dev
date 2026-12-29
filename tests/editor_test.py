import asyncio,os,glob
from playwright.async_api import async_playwright
async def main():
  async with async_playwright() as p:
    b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox']);pg=await(await b.new_context(viewport={'width':1360,'height':820})).new_page();er=[];pg.on('pageerror',lambda e:er.append(str(e)))
    f=os.path.abspath('editor/Switchboard Editor.html');await pg.goto('file://'+f.replace(' ','%20'));print('file page: secure',await pg.evaluate('isSecureContext'),'| MIDI there',await pg.evaluate('!!navigator.requestMIDIAccess'),'| folders there',await pg.evaluate('!!window.showDirectoryPicker'))
    await pg.route('https://sw.test/*',lambda r:r.fulfill(path=f,content_type='text/html'));await pg.goto('https://sw.test/')   # a real origin: private files stand in for the SD card
    pr={os.path.basename(x):open(x).read() for x in glob.glob('profiles/*.txt')}
    bad=0
    def ok(w,k,x=''):
      nonlocal bad;print('ok  ' if k else 'FAIL',w,'' if k else x);bad+=not k
    await pg.evaluate('''async pr=>{window.sent=[];const ip={id:'i',name:'Fake in',type:'input'};window.ip=ip;const op={id:'o',name:'Fake out',send:b=>sent.push([...b])};navigator.requestMIDIAccess=async()=>({inputs:new Map([['i',ip]]),outputs:new Map([['o',op]])});
      root=await navigator.storage.getDirectory();for(const n in pr)await write(await dir('profiles'),n,pr[n]);window.prompt=()=>window.ans;window.confirm=()=>true;await openRoot(root)}''',pr)
    ok('every definition opens',await pg.evaluate('defs.length')==len(pr) and await pg.evaluate('defs.every(d=>!d.err.length)'))
    await pg.click('#midi');await pg.select_option('#out','o');await pg.select_option('#in','i')
    await pg.get_by_role('button',name='K3m').click();await pg.select_option('#out','o')
    await pg.evaluate('''()=>{const m=cur.def.maps.find(m=>m.name==='Cutoff'),i=row.get(m).children[2];i.value=49;i.oninput()}''')
    ok('K3m cutoff 49, as its manual has it',await pg.evaluate('hex(sent.at(-1))')=='f0 40 00 10 00 01 0a 03 01 f7',await pg.evaluate('hex(sent.at(-1))'))
    ok("Roland's checksum",await pg.evaluate("hex(bytes({kind:2,tpl:tpl('F0 41 10 42 12 << 40 00 7F vv ck F7')},0,0))")=='f0 41 10 42 12 40 00 7f 00 41 f7')
    ok('14-bit NRPN',await pg.evaluate("hex(bytes({kind:1,a:1,b:2,wide:true},300,2))")=='b2 63 01 b2 62 02 b2 06 02 b2 26 2c')
    await pg.evaluate("ans='Dark one'");await pg.click('#snap');await pg.wait_for_timeout(300);ok('knobs saved as a patch',await pg.evaluate("pats.some(p=>p.dev==='K3m'&&p.file==='Dark one.snp')"))
    await pg.get_by_role('button',name='Fantom XR').click();await pg.select_option('#in','i')
    fx=lambda a,d:[0xf0,0x41,0x10,0,0x6b,0x12]+a+list(d)+[0,0xf7]
    msgs=[fx([0x1f,0,0,0],b'Glass Pad   '),fx([0x1f,0,2,0],b'mfx'),fx([0x1f,0,0x20,0],b'tone')]
    await pg.click('#catch');await pg.evaluate('ms=>{for(const m of ms)ip.onmidimessage({data:Uint8Array.from(m)})}',msgs);await pg.wait_for_timeout(1500)
    ok('a Fantom patch of three messages: one file, named by the synth',await pg.evaluate("pats.filter(p=>p.dev==='Fantom XR').map(p=>p.file).join()")=='Glass Pad.syx',await pg.evaluate("JSON.stringify(pats.map(p=>p.file))"))
    await pg.evaluate('sent.length=0');await pg.locator('.pt .it',has_text='Glass Pad').click();await pg.wait_for_timeout(500);ok('and it goes back the same',await pg.evaluate('JSON.stringify(sent)')==str(msgs).replace(' ',''))
    await pg.evaluate("ans='Glass 2'");await pg.locator('.pt',has_text='Glass Pad').hover();await pg.locator('.pt',has_text='Glass Pad').get_by_text('Rename').click();await pg.wait_for_timeout(300);ok('renamed',await pg.evaluate("pats.some(p=>p.file==='Glass 2.syx')&&!pats.some(p=>p.file==='Glass Pad.syx')"))
    import struct;tr=b''.join(b'\0\xf0'+bytes([len(m)-1])+bytes(m[1:]) for m in msgs)+b'\0\xff\x2f\0';open('/tmp/Fantom XR set.mid','wb').write(b'MThd\0\0\0\6\0\0\0\1\0\x60MTrk'+struct.pack('>I',len(tr))+tr)
    await pg.set_input_files('#file','/tmp/Fantom XR set.mid');await pg.wait_for_timeout(500);ok('patches inside a .mid import',await pg.evaluate("pats.some(p=>p.file==='Glass Pad.syx')"))
    await pg.locator('.pt',has_text='Glass 2').hover();await pg.locator('.pt',has_text='Glass 2').get_by_text('Delete').click();await pg.wait_for_timeout(300);ok('deleted ones are kept aside',await pg.evaluate("(async()=>!pats.some(p=>p.file==='Glass 2.syx')&&await has(await dir('patches','_deleted'),'Glass 2.syx'))()"))
    await pg.get_by_role('button',name='Prophet 08').click();await pg.click('#unit');ok('a second unit, its own channel',await pg.evaluate('cur.name+cur.chan')=='Prophet 08 21')
    await pg.evaluate('''()=>{let k=0;for(const m of cur.def.maps.slice(0,9)){const i=row.get(m).children[2];i.value=20+k++*11;i.oninput()}}''');await pg.screenshot(path='/tmp/shots/editor.png')
    await pg.get_by_role('button',name='RK-006').click();await pg.select_option('#out','o');await pg.select_option('#in','i')
    await pg.evaluate('''()=>{window.rk=Array(92).fill(0);for(let i=0;i<10;i++)rk[59+2*i]=96;rk[78]=0xfd;const op=midi.outputs.get('o'),was=op.send;op.send=b=>{was(b);b=[...b];if(b[6]===4||b[6]===3){if(b[6]===3)rk[b[8]]=b[9]|(b[7]&2?128:0);const v=rk[b[8]];setTimeout(()=>ip.onmidimessage({data:Uint8Array.from([0xf0,0,0x21,0x23,0,6,b[6]|64,v>>7?2:0,b[8],v&127,0xf7])}),1)}}}''')
    await pg.click('#sett');await pg.wait_for_function("cur.def.sets.every(m=>cur.val.has(m))",timeout=9000);ok('RK-006 read, a shift of -3 ms among it',await pg.evaluate("cur.val.get(cur.def.sets.find(m=>m.a===78))")==-3)
    await pg.locator('.k',has_text='Out 2').first.locator('select').select_option(label='run-stop');ok('output 2 to run-stop',await pg.evaluate('rk[60]')==0xb8,await pg.evaluate('rk[60]'))
    ok('no CV offered on output 5',await pg.evaluate("choicesOf(cur.def.sets.find(m=>m.a===66)).every(c=>!c.name.startsWith('CV'))"))
    await pg.evaluate("ans='Live'");await pg.click('#snap');await pg.wait_for_timeout(300);ok('the setup is kept with the patches',await pg.evaluate("pats.some(p=>p.dev==='RK-006'&&p.file==='Live.syx')"));await pg.screenshot(path='/tmp/shots/rk_editor.png')
    await pg.click('#lib');open('/tmp/Bank.syx','wb').write(b''.join(bytes([0xf0,0x41,i,1,2,0xf7]) for i in range(3))+b'\xf0\x01');open('/tmp/Tuning.syx','wb').write(bytes([0xf0,0x7e,0x7f,8,0xf7]));open('/tmp/No.syx','wb').write(b'hello')
    await pg.set_input_files('#libfile',['/tmp/Bank.syx','/tmp/Tuning.syx','/tmp/No.syx']);await pg.wait_for_timeout(300);ok('SysEx files listed, one without any refused',await pg.evaluate('files.map(f=>f.name+f.n+f.maker).join()')=='Bank.syx3Roland,Tuning.syx1any device',await pg.evaluate('files.map(f=>f.name+f.n+f.maker).join()'))
    await pg.evaluate('sent.length=0');await pg.locator('tbody tr').nth(0).click();await pg.locator('tbody tr').nth(1).click(modifiers=['Shift']);await pg.click('#libplay');await pg.wait_for_function('!going');ok('both played in order, the cut end left out',await pg.evaluate('sent.map(m=>m.length).join()')=='6,6,6,5',await pg.evaluate('JSON.stringify(sent)'))
    await pg.evaluate('libgap=400');await pg.click('#libplay');await pg.wait_for_timeout(500);await pg.click('#libplay');await pg.wait_for_function('!going');ok('Stop stops it','Stopped after' in await pg.inner_text('#say'),await pg.inner_text('#say'))
    await pg.click('#librec');await pg.evaluate('''()=>{ip.onmidimessage({data:Uint8Array.from([0xf8])});ip.onmidimessage({data:Uint8Array.from([0xf0,0x43,5,6,0xf7])})}''');await pg.wait_for_function('!rec');ok('recorded as it came',await pg.evaluate("hex(files.at(-1).b)+files.at(-1).saved")=='f0 43 05 06 f7false')
    async with pg.expect_download() as dl:
      await pg.evaluate('window.prompt=()=>"DX one"');await pg.click('#libsave')
    ok('and saved',(await dl.value).suggested_filename=='DX one.syx');await pg.screenshot(path='/tmp/shots/lib.png');await pg.click('#lib');ok('back to the synths',await pg.is_visible('#mid') and not await pg.is_visible('#libpane'))
    ok('no page errors',not er,str(er));await b.close();return bad
raise SystemExit(asyncio.run(main()))
