"""The whole app on this computer: pretend MIDI ports (ptys), pretend buttons, real files. python3 tests/app_test.py BINARY OUTDIR"""
import os,pty,tty,time,subprocess,sys,shutil,select,glob
exe,out=os.path.abspath(sys.argv[1]),os.path.abspath(sys.argv[2]);root=os.getcwd()
d='/tmp/swrun';shutil.rmtree(d,1);os.makedirs(d+'/dev');shutil.copytree('profiles',d+'/profiles');os.makedirs(d+'/import');os.makedirs(out,exist_ok=True)
open(d+'/import/K3m bank.syx','wb').write(b''.join(bytes([0xf0,0x40,0,0x20,0,1,0,i,1,2,3,0xf7]) for i in range(5))+b'\xf0\x01\x02')   # and a cut one
fx=lambda a,d:b'\xf0\x41\x10\x00\x6b\x12'+bytes(a)+d+b'\x00\xf7'
open(d+'/import/Fantom XR set.syx','wb').write(b''.join(fx([0x1f,0,0,0],n)+fx([0x1f,0,2,0],b'mfx')+fx([0x1f,0,0x20,0],b'tone') for n in(b'Glass Pad   ',b'Low Reed    ')))
m=[]
for n in('hapax','synth'):
    a,b=pty.openpty();tty.setraw(a);tty.setraw(b);os.symlink(os.ttyname(b),f'{d}/dev/{n}');m.append(a);m.append(b)
H,S=m[0],m[2]
# new route, To -> next port... : x opens the editor; field To, then On
keys='b!'+'x'+'!'+'b'+'y'+'!'+'R'+'!'+'r'*1+'dd'+'a'+'!'+'x'+'!'
env=dict(os.environ,SDL_VIDEODRIVER='dummy',SW_WINDOWED='1',SW_MIDI=d+'/dev/*',SW_KEYS=keys+'t'*0,SW_SHOTS=out+'/s')
p=subprocess.Popen([exe],cwd=d,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
def rd(fd,t):
    b=b'';e=time.time()+t
    while time.time()<e:
        if select.select([fd],[],[],.05)[0]:b+=os.read(fd,9999)
    return b
fails=0
def ok(w,k,x=''):
    global fails;print('ok  ' if k else 'FAIL',w,'' if k else x);fails+=not k
time.sleep(4.2)
got=rd(S,.3);ok('a patch sent from the library arrives whole',got==bytes([0xf0,0x40,0,0x20,0,1,0,0,1,2,3,0xf7]),got.hex())
time.sleep(0);os.write(S,bytes([0xf0,0x40,0,0x20,0,1,0,9,7,7,7,0xf7]));time.sleep(1.8)
c=[f for f in glob.glob(d+'/patches/*/*.syx') if 'Caught' in f];ok('a patch caught from the synth is kept',len(c)==1 and open(c[0],'rb').read()[7]==9,str(c))
ts=[]
for i in range(300):
    t=time.perf_counter();os.write(H,bytes([0x90,40+i%40,100]));select.select([S],[],[],1);b=os.read(S,99);ts.append(time.perf_counter()-t);assert b==bytes([0x90,40+i%40,100]),b.hex()
    os.write(H,bytes([0x80,40+i%40,0]));time.sleep(.002);rd(S,0) if 0 else (select.select([S],[],[],1),os.read(S,99))
ts.sort();ok('300 notes through; median %.2f ms, worst %.2f ms on this computer'%(ts[150]*1e3,ts[-1]*1e3),True)
os.write(H,bytes([0x90,64,99]));time.sleep(.1);rd(S,.1);time.sleep(2.2);p.terminate();
try:p.wait(3)
except Exception:p.kill()
b=rd(S,.2);ok('quitting with a note held lets it go',bytes([0x80,64,64]) in b,b.hex())
sv=open(d+'/switchboard.txt').read();ok('settings kept','route\tMIDI\tMIDI #2\t1' in sv,sv)
ok('import: five patches, the cut one left out, the file moved to done',len(glob.glob(d+'/patches/K3m/K3m bank*.syx'))==5 and os.path.exists(d+'/import/done/K3m bank.syx'),str(glob.glob(d+'/patches/*/*')))
fz=sorted(glob.glob(d+'/patches/Fantom XR/*'));ok('a patch of several messages stays one, under its own name',[os.path.basename(x) for x in fz]==['Glass Pad.syx','Low Reed.syx'] and open(fz[0],'rb').read().count(b'\xf0')==3,str(fz))
print((p.stdout.read() or b'').decode()[-700:]);sys.exit(fails)
