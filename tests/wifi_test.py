"""The real app, its web server, Chrome, and a pretend Matriarch that answers as Moog's manual says."""
import asyncio,os,pty,tty,time,subprocess,sys,shutil,threading,re,http.client,select
from playwright.async_api import async_playwright
exe=os.path.abspath(sys.argv[1]);d='/tmp/swweb';shutil.rmtree(d,1);os.makedirs(d+'/dev');shutil.copytree('profiles',d+'/profiles');shutil.copy('editor/Switchboard Editor.html',d);os.makedirs(d+'/patches/K3m');open(d+'/patches/K3m/Pad.syx','wb').write(b'\xf0\x40\x01\xf7')
m=[]
for n in('a','b'):
    x,y=pty.openpty();tty.setraw(x);tty.setraw(y);os.symlink(os.ttyname(y),f'{d}/dev/{n}');m+=[x,y]
open(d+'/switchboard.txt','w').write('switchboard\t1\nport\tMIDI\t0\tHapax\nport\tMIDI #2\t0\tMatriarch\nroute\tMIDI\tMIDI #2\t1 63 65535 -1 0 0 127 -1 -1 0 0 127\n')
glob={i:0 for i in range(75)};glob[37]=2;glob[23]=8192;log=[]
def matriarch():
    b=b''
    while 1:
        try:b+=os.read(m[2],4096)
        except OSError:return
        while b:
            if b[0]!=0xf0:
                if b[0]<0x80 or len(b)<(1 if b[0]>=0xf8 else 3):
                    if b[0]<0x80:b=b[1:];continue
                    break
                k=1 if b[0]>=0xf8 else 3;log.append(b[:k]);b=b[k:];continue
            e=b.find(0xf7)
            if e<0:break
            x,b=b[:e+1],b[e+1:];log.append(x)
            if x[:4]==b'\xf0\x04\x17\x3e' and len(x)==17:v=glob[x[4]];os.write(m[2],b'\xf0\x04\x17\x23'+bytes([x[4],v>>7,v&127])+b'\0'*7+b'\x01\0\xf7')
            if x[:4]==b'\xf0\x04\x17\x23' and len(x)==17 and x[14]==0:glob[x[4]]=x[5]<<7|x[6]
threading.Thread(target=matriarch,daemon=True).start()
P=18080;p=subprocess.Popen([exe],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_WEB=str(P),SW_KEYS='RRR!dx'+'z'*20+'!'+'d'*37+'rr!b',SW_SHOTS='/tmp/shots/w'),stdout=subprocess.DEVNULL,stderr=open('/tmp/sw.log','w'))
bad=0
def ok(w,k,x=''):
    global bad;print('ok  ' if k else 'FAIL',w,'' if k else x);bad+=not k
time.sleep(12);ok('on the Brick itself: bend range read as 2, set to 4',glob[37]==4,str(glob[37]))
def ask(me,u,b=None,h={}):
    c=http.client.HTTPConnection('127.0.0.1',P,timeout=5);c.request(me,u,b,h);r=c.getresponse();return r.status,r.read()
# the code is only on the screen: read it from the process, as an eye would
code=subprocess.run(['gdb','-p',str(p.pid),'-batch','-ex','p code_'],capture_output=True,text=True).stdout if shutil.which('gdb') else ''
code=(re.search(r'"(\d{6})',code) or [0,''])[1]
if not code:
    for l in open(f'/proc/{p.pid}/maps'):
        if l.split()[-1:]==[exe] and 'rw' in l or ('[heap]' not in l and 'rw' in l and exe in l):pass
    base=[int(l.split('-')[0],16) for l in open(f'/proc/{p.pid}/maps') if l.strip().endswith(exe)][0];sym=[l.split() for l in subprocess.run(['nm',exe],capture_output=True,text=True).stdout.splitlines() if l.endswith(' code_')][0];f=open(f'/proc/{p.pid}/mem','rb');f.seek(base+int(sym[0],16));code=f.read(6).decode()
H={'X-Code':code}
ok('no code, no entry',ask('GET','/api/ports')[0]==401 and ask('GET','/f/patches/K3m/Pad.syx')[0]==401);ok('the wrong name for it, no entry',ask('GET','/',None,{'Host':'evil.example'})[0]==403)
esc=[u for u in('/f/patches/../switchboard.txt','/f/../../etc/passwd','/f/patches/%2e%2e/switchboard.txt','/f/switchboard.txt','/f/profiles/x.sh','/f/patches/a/b/c.syx','/f//etc/passwd','/f/patches/K3m/.x.syx') if ask('GET',u,None,H)[0]!=404 or ask('PUT',u,b'x',H)[0]!=404];ok('nothing outside its own folders',not esc,str(esc))
ok('too big is refused',ask('PUT','/f/patches/K3m/big.syx',None,dict(H,**{'Content-Length':'99999999'}))[0]==413)
async def main():
  async with async_playwright() as pw:
    b=await pw.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox','--no-proxy-server']);pg=await(await b.new_context(viewport={'width':1360,'height':820})).new_page();er=[];pg.on('pageerror',lambda e:er.append(str(e)));ans=['000000',code]
    async def dlg(x):
        if x.type=='prompt':await x.accept(ans.pop(0) if ans else 'New name')
        else:await x.accept()
    pg.on('dialog',lambda x:asyncio.create_task(dlg(x)));await pg.goto(f'http://127.0.0.1:{P}/');await pg.click('#open');await pg.wait_for_function("document.getElementById('say').textContent.startsWith('Connected')",timeout=15000);ok('the page connects, after one wrong code',True)
    await pg.locator('#devs .it',has_text='Matriarch').click();await pg.select_option('#out',label='MIDI #2');await pg.select_option('#in',label='MIDI #2');await pg.click('#sett');await pg.wait_for_function("/^Read|did not/.test(document.getElementById('say').textContent)",timeout=15000);t=await pg.text_content('#say');ok('settings read over Wi-Fi: '+t,'Read 75 of 75' in t)
    await pg.evaluate("()=>{const m=cur.def.sets.find(m=>m.a===23),i=row.get(m).children[2];i.value=9000;i.oninput()}");await pg.wait_for_timeout(600);ok('and changed (a 14-bit one)',glob[23]==9000,str(glob[23]));await pg.screenshot(path='/tmp/shots/settings.png')
    svc=[b'\xf0\x04\x17\x50'+bytes([i])+b'\xf7' for i in range(25)];open('/tmp/Matriarch_Pot_Cal_LOW.syx','wb').write(b''.join(svc));await pg.set_input_files('#sfile','/tmp/Matriarch_Pot_Cal_LOW.syx');await pg.wait_for_timeout(800)
    ok('a service file kept as it came',open(d+'/service/Matriarch/Matriarch_Pot_Cal_LOW.syx','rb').read()==b''.join(svc))
    log.clear();await pg.locator('.svc .it').click()
    for i in range(35):os.write(m[0],bytes([0xf8,0x90,60,i+1]));await asyncio.sleep(.1)
    await asyncio.sleep(1.5);i0=log.index(svc[0]);i1=log.index(svc[-1]);ok('service file sent whole, nothing let in among it',log[i0:i1+1]==svc,str(len(log[i0:i1+1])));os.write(m[0],bytes([0x90,61,9]));await asyncio.sleep(.2);ok('and playing goes on after',bytes([0x90,61,9]) in log)
    ans.append('New name');await pg.locator('.pt',has_text='Pad').hover();await pg.locator('.pt',has_text='Pad').get_by_text('Rename').click();await pg.wait_for_timeout(700);ok('renamed on the card',os.path.exists(d+'/patches/K3m/New name.syx') and not os.path.exists(d+'/patches/K3m/Pad.syx'),str(os.listdir(d+'/patches/K3m')))
    ok('no page errors',not er,str(er));await b.close()
asyncio.run(main());p.terminate();time.sleep(.6);L=open('/tmp/sw.log').read();ok('no memory errors','ERROR' not in L and 'runtime error' not in L,L[-1500:]);sys.exit(bad)
