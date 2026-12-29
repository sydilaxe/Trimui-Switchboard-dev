"""The RK-006's settings page, with a pretend RK-006 that answers as Retrokits' manual says. python3 tests/rk006_test.py BINARY OUTDIR"""
import os,pty,tty,time,subprocess,sys,shutil,select,threading
exe=os.path.abspath(sys.argv[1]);out=os.path.abspath(sys.argv[2]);d='/tmp/swrun3';shutil.rmtree(d,1);os.makedirs(d+'/dev');os.makedirs(out,exist_ok=True);shutil.copytree('profiles',d+'/profiles')
a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),d+'/dev/rk')
open(d+'/switchboard.txt','w').write('switchboard\t1\nport\tMIDI\t0\tRK-006\n')
rk=[0]*92;rk[78]=0xfd
for i in range(10):rk[59+2*i]=96
log=[];stop=False
def dev():
    buf=b''
    while not stop:
        if not select.select([a],[],[],.05)[0]:continue
        buf+=os.read(a,999)
        while b'\xf7' in buf:
            m,buf=buf.split(b'\xf7',1);m=m[m.index(0xf0):];assert m[:6]==bytes.fromhex('f00021230006'),m.hex();c=m[6]
            if c!=4:log.append(m[6:])
            if c==3:rk[m[8]]=m[9]|(m[7]&2)<<6
            if c in(3,4):v=rk[m[8]];os.write(a,m[:6]+bytes([c|64,(v>>7)<<1,m[8],v&127,0xf7]))
            if c in(7,15):os.write(a,m[:6]+bytes([c|64,0,0,0xf7]))
threading.Thread(target=dev,daemon=True).start()
w='.'*14
keys='RRRx'+w+'!'+'ddddd'+'r'*7+'!'+'s'+'a'+'ra'+'y'+'!'+'x'+w+'b'+'!'+'x'+w+'uuuu'+'!'+'a'+'!'+'a'+w+w+'L!'+'L!'+'b'+'ddraaa!x'+'..!'
env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys,SW_SHOTS=out+'/rk')
p=subprocess.Popen([exe],cwd=d,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT);time.sleep(len(keys)*.155+4);stop=True;p.terminate()
o=p.communicate()[0].decode();fails=0
def ok(w,k,x=''):
    global fails;print('ok  ' if k else 'FAIL',w,'' if k else x);fails+=not k
ok('seven presses right on output 2: run-stop',rk[60]==0xb8,hex(rk[60]))
import glob;f=glob.glob(d+'/patches/RK-006/*.syx');s=open(f[0],'rb').read() if f else b'';ms=[x for x in s.split(b'\xf7') if x]
ok('the setup is one patch of 38 settings, without the USB one',len(f)==1 and len(ms)==38 and not any(m[8]==3 for m in ms),str(f)+str(len(ms)))
ok('and it holds what is in the RK',all(rk[m[8]]==m[9]|(m[7]&2)<<6 for m in ms))
ok('keeping it in user 1 only after yes',log[-1]==bytes([7,0,10]),str(log[-3:]));ok('no trouble in the app','ERROR' not in o and 'runtime' not in o,o[-900:]);print(f,o[-300:]);sys.exit(fails)
